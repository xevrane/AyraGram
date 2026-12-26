// AyraGram: a PIN on separate chats.
#include "ayra/ui/ayra_chat_lock.h"

#include "ayra/ui/ayra_tint.h"
#include "base/openssl_help.h"
#include "base/random.h"
#include "base/call_delayed.h"
#include "base/timer.h"
#include "base/unixtime.h"
#include "base/weak_ptr.h"
#include "core/application.h"
#include "data/data_channel.h"
#include "data/data_chat.h"
#include "data/data_folder.h"
#include "data/data_forum.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_thread.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/view/history_view_chat_section.h"
#include "history/view/history_view_scheduled_section.h"
#include "info/info_content_widget.h"
#include "info/info_memento.h"
#include "intro/intro_code_input.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "settings.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/toast/toast.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "mainwidget.h"
#include "window/notifications_manager.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"

#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSaveFile>

namespace Ayra::ChatLock {
namespace {

constexpr auto kCloseDelay = crl::time(150);

constexpr auto kDigits = 4;
constexpr auto kIterations = 200'000;
constexpr auto kSaltSize = 32;
constexpr auto kFreeTries = 5;
constexpr auto kFirstWait = 30;
constexpr auto kMaxWait = 3600;
constexpr auto kIdleHide = 5 * 60 * crl::time(1000);
constexpr auto kIdleCheck = 15 * crl::time(1000);

using Id = std::pair<uint64, uint64>; // Account, chat.

struct Shown {
	base::weak_ptr<Main::Session> session;
	PeerId peerId = 0;
};

struct State {
	QByteArray salt;
	QByteArray hash;
	int tries = 0;
	TimeId waitTill = 0;
	base::flat_set<Id> locked;
	base::flat_map<Id, Shown> shown;
	rpl::event_stream<> changes;
	int version = 0;
	base::weak_qptr<Ui::BoxContent> box;
	std::unique_ptr<base::Timer> idle;
	rpl::lifetime lifetime;
};

[[nodiscard]] QString Path() {
	return cWorkingDir() + u"tdata/ayra_chat_lock.json"_q;
}

void Load(State &state) {
	auto file = QFile(Path());
	if (!file.open(QIODevice::ReadOnly)) {
		return;
	}
	const auto data = QJsonDocument::fromJson(file.readAll()).object();
	state.salt = QByteArray::fromBase64(data[u"salt"_q].toString().toLatin1());
	state.hash = QByteArray::fromBase64(data[u"hash"_q].toString().toLatin1());
	state.tries = data[u"tries"_q].toInt();
	state.waitTill = TimeId(data[u"wait"_q].toDouble());
	for (const auto &value : data[u"chats"_q].toArray()) {
		const auto parts = value.toString().split(u':');
		if (parts.size() == 2) {
			state.locked.emplace(
				parts[0].toULongLong(),
				parts[1].toULongLong());
		}
	}
}

void Save(const State &state) {
	auto chats = QJsonArray();
	for (const auto &[account, chat] : state.locked) {
		chats.push_back(
			QString::number(account) + ':' + QString::number(chat));
	}
	auto data = QJsonObject();
	data.insert(u"salt"_q, QString::fromLatin1(state.salt.toBase64()));
	data.insert(u"hash"_q, QString::fromLatin1(state.hash.toBase64()));
	data.insert(u"tries"_q, state.tries);
	data.insert(u"wait"_q, double(state.waitTill));
	data.insert(u"chats"_q, chats);
	auto file = QSaveFile(Path());
	if (!file.open(QIODevice::WriteOnly)
		|| file.write(QJsonDocument(data).toJson()) < 0
		|| !file.commit()) {
		LOG(("Chat Lock Error: could not save the locks."));
	}
}

[[nodiscard]] State &Get() {
	static const auto result = [] {
		// Not destroyed, sessions can use it while quitting.
		const auto state = new State();
		Load(*state);
		return state;
	}();
	return *result;
}

[[nodiscard]] Id IdOf(not_null<const PeerData*> peer) {
	return { peer->session().userId().bare, peer->id.value };
}

[[nodiscard]] const PeerData *Canonical(not_null<const PeerData*> peer) {
	const auto to = peer->migrateTo();
	return to ? to : peer.get();
}

[[nodiscard]] bool LockedExact(not_null<const PeerData*> peer) {
	return Get().locked.contains(IdOf(peer));
}

[[nodiscard]] QByteArray Hash(const QString &pin, const QByteArray &salt) {
	const auto bytes = pin.toUtf8();
	const auto result = openssl::Pbkdf2Sha512(
		bytes::make_span(bytes),
		bytes::make_span(salt),
		kIterations);
	return QByteArray(
		reinterpret_cast<const char*>(result.data()),
		int(result.size()));
}

void SetPin(const QString &pin) {
	auto &state = Get();
	state.salt = QByteArray(kSaltSize, Qt::Uninitialized);
	base::RandomFill(state.salt.data(), state.salt.size());
	state.hash = Hash(pin, state.salt);
	state.tries = 0;
	state.waitTill = 0;
	Save(state);
}

[[nodiscard]] int WaitSeconds() {
	auto &state = Get();
	const auto left = state.waitTill - base::unixtime::now();
	// Moving the clock back should not make the wait longer.
	return std::clamp(int(left), 0, kMaxWait);
}

[[nodiscard]] bool CheckPin(const QString &pin) {
	auto &state = Get();
	if (Hash(pin, state.salt) == state.hash) {
		state.tries = 0;
		state.waitTill = 0;
		Save(state);
		return true;
	}
	++state.tries;
	if (state.tries >= kFreeTries) {
		const auto power = std::min(state.tries - kFreeTries, 7);
		state.waitTill = base::unixtime::now()
			+ std::min(kFirstWait << power, kMaxWait);
	}
	Save(state);
	return false;
}

void Changed(not_null<Main::Session*> session, PeerId peerId) {
	auto &state = Get();
	++state.version;
	const auto peer = session->data().peerLoaded(peerId);
	if (const auto history = peer
		? session->data().historyLoaded(peer)
		: nullptr) {
		if (Hidden(peer)) {
			Core::App().notifications().clearFromHistory(history);
		}
		history->updateChatListEntry();
		if (const auto folder = history->folder()) {
			folder->updateChatListEntry();
		}
	}
	state.changes.fire({});
}

[[nodiscard]] PeerData *ActivePeer(not_null<Window::Controller*> window) {
	const auto id = window->id();
	if (id.thread) {
		return id.thread->peer();
	}
	const auto controller = window->sessionController();
	return controller ? controller->activeChatCurrent().peer() : nullptr;
}

[[nodiscard]] PeerData *ForumPeer(not_null<Window::Controller*> window) {
	const auto controller = window->sessionController();
	const auto forum = controller
		? controller->shownForum().current()
		: nullptr;
	return forum ? forum->peer().get() : nullptr;
}

[[nodiscard]] PeerData *SidePeer(not_null<Window::Controller*> window) {
	const auto controller = window->sessionController();
	const auto content = controller
		? controller->widget()->sessionContent()
		: nullptr;
	return content ? content->sideChatPeer() : nullptr;
}

// Closes everything where this chat is still on the screen.
void CloseShown(Id id) {
	Core::App().enumerateWindows([&](not_null<Window::Controller*> window) {
		const auto peer = SidePeer(window);
		if (peer && IdOf(Canonical(peer)) == id) {
			window->sessionController()->content()->closeSideChat();
		}
	});
	auto windows = std::vector<not_null<Window::Controller*>>();
	Core::App().enumerateWindows([&](not_null<Window::Controller*> window) {
		const auto peer = ActivePeer(window);
		const auto forum = ForumPeer(window);
		if ((peer && IdOf(Canonical(peer)) == id)
			|| (forum && IdOf(Canonical(forum)) == id)) {
			windows.push_back(window);
		}
	});
	if (windows.empty()) {
		return;
	}
	Core::App().hideMediaView();
	for (const auto &window : windows) {
		if (window->id().thread) {
			Core::App().closeWindow(window);
		} else if (const auto controller = window->sessionController()) {
			window->hideSettingsAndLayer(anim::type::instant);
			controller->clearSectionStack(Window::SectionShow(
				Window::SectionShow::Way::ClearStack,
				anim::type::instant));
			const auto forum = ForumPeer(window);
			if (forum && IdOf(Canonical(forum)) == id) {
				controller->closeForum();
			}
		}
	}
}

void HideId(Id id, bool close) {
	auto &state = Get();
	const auto i = state.shown.find(id);
	if (i == end(state.shown)) {
		return;
	}
	const auto data = i->second;
	state.shown.erase(i);
	if (close) {
		CloseShown(id);
	}
	if (const auto session = data.session.get()) {
		Changed(session, data.peerId);
	}
}

void HideAll() {
	auto ids = std::vector<Id>();
	for (const auto &[id, data] : Get().shown) {
		ids.push_back(id);
	}
	for (const auto &id : ids) {
		HideId(id, true);
	}
}

// A chat hides again once nobody looks at it.
void HideLeft() {
	auto &state = Get();
	if (state.shown.empty() || !Core::IsAppLaunched() || Core::Quitting()) {
		return;
	}
	auto active = base::flat_set<Id>();
	Core::App().enumerateWindows([&](not_null<Window::Controller*> window) {
		if (const auto peer = ActivePeer(window)) {
			active.emplace(IdOf(Canonical(peer)));
		}
		if (const auto peer = ForumPeer(window)) {
			active.emplace(IdOf(Canonical(peer)));
		}
		if (const auto peer = SidePeer(window)) {
			active.emplace(IdOf(Canonical(peer)));
		}
	});
	auto left = std::vector<Id>();
	for (const auto &[id, data] : state.shown) {
		if (!active.contains(id)) {
			left.push_back(id);
		}
	}
	for (const auto &id : left) {
		HideId(id, false);
	}
}

void Show(not_null<PeerData*> peer) {
	const auto id = IdOf(peer);
	Get().shown[id] = Shown{
		.session = base::make_weak(&peer->session()),
		.peerId = peer->id,
	};
	Changed(&peer->session(), peer->id);
}

void PaintLock(QPainter &p, QRectF circle) {
	auto hq = PainterHighQualityEnabler(p);
	auto gradient = QLinearGradient(circle.topLeft(), circle.bottomLeft());
	gradient.setColorAt(0., Themed(QColor(0xA9, 0x8F, 0xF5)));
	gradient.setColorAt(1., Themed(QColor(0x71, 0x55, 0xD0)));
	p.setPen(Qt::NoPen);
	p.setBrush(gradient);
	p.drawEllipse(circle);

	const auto unit = circle.width() / 48.;
	const auto center = circle.center();
	p.setBrush(Qt::white);
	p.drawRoundedRect(
		QRectF(
			center.x() - 8.5 * unit,
			center.y() - 2.5 * unit,
			17. * unit,
			13. * unit),
		3.5 * unit,
		3.5 * unit);
	auto pen = QPen(Qt::white, 2.6 * unit);
	pen.setCapStyle(Qt::FlatCap);
	p.setPen(pen);
	p.setBrush(Qt::NoBrush);
	auto path = QPainterPath();
	path.moveTo(center.x() - 5. * unit, center.y() - 2. * unit);
	path.lineTo(center.x() - 5. * unit, center.y() - 6. * unit);
	path.arcTo(
		QRectF(
			center.x() - 5. * unit,
			center.y() - 11. * unit,
			10. * unit,
			10. * unit),
		180.,
		-180.);
	path.lineTo(center.x() + 5. * unit, center.y() - 2. * unit);
	p.drawPath(path);
}

struct PinArgs {
	QString title;
	QString about;
	bool create = false;
	Fn<void(QString)> done;
};

void PinBox(not_null<Ui::GenericBox*> box, PinArgs &&args) {
	struct State {
		QString first;
		base::Timer timer;
	};
	const auto state = box->lifetime().make_state<State>();
	box->setNoContentMargin(true);
	box->setStyle(st::localAutomationBox);
	box->setWidth(st::boxWidth);
	box->addTopButton(st::boxTitleClose, [=] { box->closeBox(); });

	const auto size = style::ConvertScale(64);
	const auto icon = box->addRow(
		object_ptr<Ui::RpWidget>(box),
		QMargins(0, style::ConvertScale(32), 0, style::ConvertScale(14)));
	icon->resize(size, size);
	icon->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(icon);
		PaintLock(p, QRectF((icon->width() - size) / 2., 0., size, size));
	}, icon->lifetime());

	const auto margin = style::ConvertScale(24);
	const auto title = box->addRow(
		object_ptr<Ui::FlatLabel>(box, args.title, st::changePhoneTitle),
		QMargins(margin, 0, margin, style::ConvertScale(4)),
		style::al_top);
	const auto about = box->addRow(
		object_ptr<Ui::FlatLabel>(
			box,
			args.about,
			st::changePhoneDescription),
		QMargins(margin, 0, margin, style::ConvertScale(18)),
		style::al_justify);
	const auto input = box->addRow(
		object_ptr<Ui::CodeInput>(box),
		QMargins(0, 0, 0, style::ConvertScale(10)),
		style::al_top);
	input->setDigitsCountMax(kDigits);
	input->setHiddenDigits(true);
	const auto error = box->addRow(
		object_ptr<Ui::FlatLabel>(
			box,
			QString(),
			st::changePhoneDescription),
		QMargins(margin, 0, margin, style::ConvertScale(24)),
		style::al_justify);
	const auto forgot = u"Forgot the PIN? Log out of this account and "
		"log in again, that removes its locks."_q;
	const auto idle = args.create ? QString(' ') : forgot;
	const auto showError = [=](const QString &text) {
		error->setTextColorOverride(st::boxTextFgError->c);
		error->setText(text);
	};
	const auto showIdle = [=] {
		error->setTextColorOverride(std::nullopt);
		error->setText(idle);
	};
	showIdle();

	const auto updateWait = [=] {
		const auto wait = WaitSeconds();
		if (wait > 0) {
			input->setDisabled(true);
			showError(u"Too many tries. Wait "_q
				+ (wait >= 60
					? (QString::number((wait + 59) / 60) + u" min."_q)
					: (QString::number(wait) + u" sec."_q)));
			state->timer.callOnce(1000);
		} else {
			input->setDisabled(false);
			showIdle();
			input->clear();
			input->setFocus();
		}
	};
	state->timer.setCallback(updateWait);

	const auto entered = [=, done = args.done](QString pin) {
		if (args.create) {
			if (state->first.isEmpty()) {
				state->first = pin;
				title->setText(u"Type it again"_q);
				about->setText(u"Just to be sure."_q);
				showIdle();
				input->clear();
				return;
			} else if (state->first != pin) {
				state->first = QString();
				title->setText(args.title);
				about->setText(args.about);
				input->showError();
				showError(u"The PINs are different. Start again."_q);
				return;
			}
		} else if (WaitSeconds() > 0) {
			return;
		} else if (!CheckPin(pin)) {
			input->showError();
			if (WaitSeconds() > 0) {
				updateWait();
			} else {
				showError(u"Wrong PIN."_q);
			}
			return;
		}
		// Closing right now would type the last digit in the chat behind.
		base::call_delayed(kCloseDelay, box, [=, callback = done] {
			const auto copy = callback;
			box->closeBox();
			copy(pin);
		});
	};
	input->codeCollected() | rpl::on_next([=](QString pin) {
		// The input still moves to its last digit after this event.
		crl::on_main(input, [=] { entered(pin); });
	}, input->lifetime());

	box->setFocusCallback([=] { input->setFocus(); });
	if (!args.create && WaitSeconds() > 0) {
		box->setShowFinishedCallback(updateWait);
	}
}

void ShowPinBox(
		not_null<Window::SessionController*> controller,
		PinArgs &&args) {
	auto &state = Get();
	if (const auto was = state.box.get()) {
		was->closeBox();
	}
	state.box = controller->show(Box(PinBox, std::move(args)));
}

void ShowCreate(
		not_null<Window::SessionController*> controller,
		Fn<void()> done) {
	ShowPinBox(controller, {
		.title = u"Choose a PIN"_q,
		.about = u"4 digits. The same PIN opens all your locked chats."_q,
		.create = true,
		.done = [=](QString pin) {
			SetPin(pin);
			done();
		},
	});
}

} // namespace

bool Locked(not_null<const PeerData*> peer) {
	if (Get().locked.empty()) {
		return false;
	} else if (LockedExact(peer)) {
		return true;
	} else if (const auto to = peer->migrateTo()) {
		return LockedExact(to);
	} else if (const auto from = peer->migrateFrom()) {
		return LockedExact(from);
	}
	return false;
}

bool Hidden(not_null<const PeerData*> peer) {
	return Locked(peer) && !Get().shown.contains(IdOf(Canonical(peer)));
}

QString HiddenName() {
	return u"Locked chat"_q;
}

QString HiddenText() {
	return u"Enter the PIN to open"_q;
}

int Version() {
	return Get().version;
}

void Attach(not_null<Window::SessionController*> controller) {
	auto &state = Get();
	if (!state.idle) {
		state.idle = std::make_unique<base::Timer>([] {
			if (Core::IsAppLaunched()
				&& !Core::Quitting()
				&& !Get().shown.empty()
				&& (crl::now() - Core::App().lastNonIdleTime()
					>= kIdleHide)) {
				HideAll();
			}
		});
		state.idle->callEach(kIdleCheck);
		Core::App().passcodeLockChanges(
		) | rpl::filter(rpl::mappers::_1) | rpl::on_next([] {
			HideAll();
		}, state.lifetime);
	}
	controller->activeChatChanges(
	) | rpl::on_next([] {
		crl::on_main([] { HideLeft(); });
	}, controller->lifetime());
	controller->shownForum().changes(
	) | rpl::on_next([] {
		crl::on_main([] { HideLeft(); });
	}, controller->lifetime());
	controller->lifetime().add([] {
		crl::on_main([] { HideLeft(); });
	});
}

bool Ask(
		not_null<Window::SessionController*> controller,
		PeerData *peer,
		Fn<void()> done) {
	if (!peer || !Hidden(peer)) {
		return false;
	}
	const auto main = not_null(
		const_cast<PeerData*>(Canonical(not_null<const PeerData*>(peer))));
	ShowPinBox(controller, {
		.title = HiddenName(),
		.about = u"Enter your PIN to open it."_q,
		.done = crl::guard(controller, [=](QString) {
			Show(main);
			done();
		}),
	});
	return true;
}

PeerData *PeerOf(Window::SectionMemento *memento) {
	if (const auto chat = dynamic_cast<HistoryView::ChatMemento*>(memento)) {
		return chat->id().history->peer;
	} else if (const auto info = dynamic_cast<Info::Memento*>(memento)) {
		return info->stackSize() ? info->content()->peer() : nullptr;
	} else if (const auto scheduled
		= dynamic_cast<HistoryView::ScheduledMemento*>(memento)) {
		return scheduled->getHistory()->peer;
	}
	return nullptr;
}

void Lock(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer) {
	const auto main = not_null(
		const_cast<PeerData*>(Canonical(not_null<const PeerData*>(peer))));
	const auto finish = crl::guard(controller, [=] {
		auto &state = Get();
		const auto id = IdOf(main);
		state.locked.emplace(id);
		Save(state);
		CloseShown(id);
		Changed(&main->session(), main->id);
		controller->showToast(
			u"Locked. It hides again each time you leave it."_q);
	});
	if (Get().hash.isEmpty()) {
		ShowCreate(controller, finish);
	} else {
		finish();
	}
}

void RemoveLock(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer) {
	const auto finish = [=] {
		auto &state = Get();
		const auto main = Canonical(not_null<const PeerData*>(peer));
		state.shown.remove(IdOf(main));
		state.locked.remove(IdOf(main));
		if (const auto from = main->migrateFrom()) {
			state.locked.remove(IdOf(from));
		}
		Save(state);
		Changed(&main->session(), main->id);
		controller->showToast(u"The lock is removed."_q);
	};
	// Always asks, also when the chat is open right now.
	ShowPinBox(controller, {
		.title = u"Remove the lock?"_q,
		.about = u"Enter your PIN to confirm."_q,
		.done = crl::guard(controller, [=](QString) { finish(); }),
	});
}

void HideNow(not_null<PeerData*> peer) {
	HideId(IdOf(Canonical(not_null<const PeerData*>(peer))), true);
}

void CheckLeft() {
	crl::on_main([] { HideLeft(); });
}

void AccountLoggedOut(uint64 selfId) {
	auto &state = Get();
	auto removed = false;
	for (auto i = begin(state.locked); i != end(state.locked);) {
		if (i->first == selfId) {
			i = state.locked.erase(i);
			removed = true;
		} else {
			++i;
		}
	}
	if (!removed) {
		return;
	}
	if (state.locked.empty()) {
		state.salt = state.hash = QByteArray();
		state.tries = 0;
		state.waitTill = 0;
	}
	Save(state);
	++state.version;
	state.changes.fire({});
}

rpl::producer<QString> SettingsLabel() {
	return rpl::single(
		rpl::empty
	) | rpl::then(Get().changes.events()) | rpl::map([] {
		const auto count = int(Get().locked.size());
		return !count
			? tr::lng_settings_cloud_password_off(tr::now)
			: (count == 1)
			? u"1 chat"_q
			: (QString::number(count) + u" chats"_q);
	});
}

void ShowSettings(not_null<Window::SessionController*> controller) {
	if (Get().hash.isEmpty()) {
		controller->showToast(
			u"Right-click any chat in the list and choose Lock Chat."_q);
		return;
	}
	ShowPinBox(controller, {
		.title = u"Change the PIN"_q,
		.about = u"First enter the one you use now."_q,
		.done = crl::guard(controller, [=](QString) {
			ShowCreate(controller, crl::guard(controller, [=] {
				controller->showToast(u"The PIN is changed."_q);
			}));
		}),
	});
}

void PaintUserpic(QPainter &p, int x, int y, int size) {
	PaintLock(p, QRectF(x, y, size, size));
}

} // namespace Ayra::ChatLock
