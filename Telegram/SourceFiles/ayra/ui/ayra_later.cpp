// AyraGram: snoozed chats and the list of people who wait for a reply.
#include "ayra/ui/ayra_later.h"
#include "ayra/ayra_features.h"
#include "ayra/ui/ayra_list.h"

#include "api/api_common.h"
#include "apiwrap.h"
#include "ayra/ui/ayra_chat_lock.h"
#include "base/timer.h"
#include "base/unixtime.h"
#include "core/application.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "dialogs/dialogs_indexed_list.h"
#include "dialogs/dialogs_main_list.h"
#include "dialogs/dialogs_row.h"
#include "history/history.h"
#include "history/history_item.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "mainwidget.h"
#include "menu/menu_mark_as_read.h"
#include "settings.h"
#include "ui/abstract_button.h"
#include "ui/boxes/choose_date_time.h"
#include "ui/filter_icons.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/userpic_view.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/menu/menu_add_action_callback.h"
#include "ui/widgets/popup_menu.h"
#include "ui/widgets/side_bar_button.h"
#include "ui/wrap/slide_wrap.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_controller.h"
#include "window/notifications_manager.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_widgets.h"
#include "styles/style_window.h"

#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSaveFile>

namespace Ayra::Later {
namespace {

constexpr auto kCheckEach = 10 * crl::time(1000);
constexpr auto kRecount = crl::time(1000);
constexpr auto kForgetBack = 7 * 86400;
constexpr auto kWaitingDays = 30;
constexpr auto kDay = 86400;
constexpr auto kTextLimit = 4096;

using Id = std::pair<uint64, uint64>; // Account, chat.

struct State {
	base::flat_map<Id, TimeId> snoozed;
	base::flat_map<Id, TimeId> back;
	base::flat_map<Id, int64> done; // The last message without a reply.
	rpl::event_stream<> snoozedChanges;
	rpl::event_stream<> waitingChanges;
	base::flat_set<uint64> attached;
	std::unique_ptr<base::Timer> check;
	std::unique_ptr<base::Timer> recount;
};

[[nodiscard]] int S(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] QString Path() {
	return cWorkingDir() + u"tdata/ayra_later.json"_q;
}

template <typename Value>
void LoadMap(const QJsonValue &from, base::flat_map<Id, Value> &to) {
	const auto object = from.toObject();
	for (auto i = object.begin(); i != object.end(); ++i) {
		const auto parts = i.key().split(u':');
		if (parts.size() == 2) {
			to.emplace(
				Id(parts[0].toULongLong(), parts[1].toULongLong()),
				Value(i.value().toDouble()));
		}
	}
}

template <typename Value>
[[nodiscard]] QJsonObject SaveMap(const base::flat_map<Id, Value> &from) {
	auto result = QJsonObject();
	for (const auto &[id, value] : from) {
		result.insert(
			QString::number(id.first) + ':' + QString::number(id.second),
			double(value));
	}
	return result;
}

void Load(State &state) {
	auto file = QFile(Path());
	if (!file.open(QIODevice::ReadOnly)) {
		return;
	}
	const auto data = QJsonDocument::fromJson(file.readAll()).object();
	LoadMap(data[u"snoozed"_q], state.snoozed);
	LoadMap(data[u"back"_q], state.back);
	LoadMap(data[u"done"_q], state.done);
	const auto old = base::unixtime::now() - kForgetBack;
	for (auto i = begin(state.back); i != end(state.back);) {
		i = (i->second < old) ? state.back.erase(i) : (i + 1);
	}
}

void Save(const State &state) {
	auto data = QJsonObject();
	data.insert(u"snoozed"_q, SaveMap(state.snoozed));
	data.insert(u"back"_q, SaveMap(state.back));
	data.insert(u"done"_q, SaveMap(state.done));
	auto file = QSaveFile(Path());
	if (!file.open(QIODevice::WriteOnly)
		|| file.write(QJsonDocument(data).toJson()) < 0
		|| !file.commit()) {
		LOG(("Later Error: could not save the lists."));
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

[[nodiscard]] QString NameOf(not_null<PeerData*> peer) {
	return ChatLock::Hidden(peer)
		? ChatLock::HiddenName()
		: peer->isSelf()
		? tr::lng_saved_messages(tr::now)
		: peer->name();
}

[[nodiscard]] TimeId At(QDate date, int hour) {
	return base::unixtime::serialize(QDateTime(date, QTime(hour, 0)));
}

[[nodiscard]] QString TimeText(TimeId time) {
	return QLocale().toString(
		base::unixtime::parse(time).time(),
		QLocale::ShortFormat);
}

[[nodiscard]] QString WhenText(TimeId time) {
	const auto date = base::unixtime::parse(time).date();
	const auto days = QDate::currentDate().daysTo(date);
	return (days <= 0)
		? TimeText(time)
		: (days == 1)
		? u"tomorrow, "_q + TimeText(time)
		: (days < 7)
		? langDayOfWeekFull(date) + u", "_q + TimeText(time)
		: langDayOfMonth(date) + u", "_q + TimeText(time);
}

[[nodiscard]] QString AgoText(TimeId time) {
	const auto passed = std::max(base::unixtime::now() - time, 0);
	const auto plural = [](int count, const QString &word) {
		return QString::number(count)
			+ ' '
			+ word
			+ (count == 1 ? QString() : u"s"_q);
	};
	return (passed < 60)
		? u"just now"_q
		: (passed < 3600)
		? plural(passed / 60, u"minute"_q)
		: (passed < kDay)
		? plural(passed / 3600, u"hour"_q)
		: plural(passed / kDay, u"day"_q);
}

void BringBack(Id id) {
	auto &state = Get();
	if (!state.snoozed.remove(id)) {
		return;
	}
	state.back[id] = base::unixtime::now();
	Save(state);
	Core::App().enumerateWindows([&](not_null<Window::Controller*> window) {
		const auto controller = window->sessionController();
		if (!controller
			|| controller->session().userId().bare != id.first) {
			return;
		}
		auto &owner = controller->session().data();
		const auto peer = owner.peerLoaded(PeerId(PeerIdHelper{ id.second }));
		const auto history = peer ? owner.historyLoaded(peer) : nullptr;
		if (history) {
			history->updateChatListSortPosition();
			history->updateChatListExistence();
			if (controller->isPrimary()) {
				controller->showToast(NameOf(peer) + u" is back."_q);
			}
		}
	});
	state.snoozedChanges.fire({});
}

void CheckSnoozed() {
	const auto now = base::unixtime::now();
	auto ready = std::vector<Id>();
	for (const auto &[id, till] : Get().snoozed) {
		if (till <= now) {
			ready.push_back(id);
		}
	}
	for (const auto &id : ready) {
		BringBack(id);
	}
}

[[nodiscard]] HistoryItem *WaitingItem(not_null<History*> history) {
	const auto user = history->peer->asUser();
	if (!user
		|| user->isSelf()
		|| user->isBot()
		|| user->isSupport()
		|| user->isServiceUser()
		|| user->isNotificationsUser()
		|| user->isInaccessible()
		|| user->isBlocked()
		|| ChatLock::Hidden(user)) {
		return nullptr;
	}
	const auto last = history->lastMessage();
	if (!last
		|| last->out()
		|| last->isService()
		|| !last->isRegular()
		|| (last->date() < base::unixtime::now() - kWaitingDays * kDay)) {
		return nullptr;
	}
	const auto &done = Get().done;
	const auto i = done.find(IdOf(user));
	return (i != end(done) && i->second >= last->id.bare) ? nullptr : last;
}

[[nodiscard]] std::vector<not_null<HistoryItem*>> CollectWaiting(
		not_null<Main::Session*> session) {
	auto result = std::vector<not_null<HistoryItem*>>();
	for (const auto &row : session->data().chatsList()->indexed()->all()) {
		if (const auto history = row->history()) {
			if (const auto item = WaitingItem(history)) {
				result.push_back(item);
			}
		}
	}
	ranges::sort(result, ranges::less(), &HistoryItem::date);
	return result;
}

void ScheduleRecount() {
	auto &state = Get();
	if (state.recount && !state.recount->isActive()) {
		state.recount->callOnce(kRecount);
	}
}

[[nodiscard]] QColor Accent() {
	return st::windowActiveTextFg->c;
}

[[nodiscard]] QColor Soft(float64 alpha) {
	auto result = Accent();
	result.setAlphaF(alpha);
	return result;
}

// A small button with only a text.
class Pill final : public Ui::AbstractButton {
public:
	Pill(QWidget *parent, const QString &text, bool filled)
	: AbstractButton(parent)
	, _text(text)
	, _filled(filled) {
		resize(
			st::semiboldFont->width(text) + S(filled ? 26 : 16),
			S(32));
		setAccessibleName(text);
	}

private:
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		auto hq = PainterHighQualityEnabler(p);
		const auto over = isOver() || isDown();
		if (_filled) {
			p.setPen(Qt::NoPen);
			p.setBrush(Soft(over ? 0.28 : 0.18));
			p.drawRoundedRect(rect(), S(10), S(10));
		}
		p.setFont(st::semiboldFont);
		p.setPen((_filled || over) ? Accent() : st::windowSubTextFg->c);
		p.drawText(rect(), _text, style::al_center);
	}
	void onStateChanged(State was, StateChangeSource source) override {
		update();
	}

	const QString _text;
	const bool _filled = false;

};

struct RowData {
	not_null<PeerData*> peer;
	QString text;
	QString right;
	bool late = false;
	QString quiet; // The button without a background.
	Fn<void()> quietClick;
	QString main;
	Fn<void()> mainClick;
	Fn<void()> open;
};

class Row final : public Ui::AbstractButton {
public:
	Row(QWidget *parent, RowData &&data)
	: AbstractButton(parent)
	, _data(std::move(data))
	, _hidden(ChatLock::Hidden(_data.peer))
	, _name(NameOf(_data.peer)) {
		const auto add = [&](const QString &text, bool filled, Fn<void()> f) {
			if (text.isEmpty()) {
				return (Pill*)nullptr;
			}
			const auto result = Ui::CreateChild<Pill>(this, text, filled);
			result->setClickedCallback(std::move(f));
			result->hide();
			return result;
		};
		_quiet = add(_data.quiet, false, _data.quietClick);
		_main = add(_data.main, true, _data.mainClick);
		setClickedCallback(_data.open);
		setAccessibleName(_name + u", "_q + _data.text);
		_data.peer->session().downloaderTaskFinished(
		) | rpl::on_next([=] { update(); }, lifetime());
	}

	void setChosen(bool chosen) {
		if (_chosen != chosen) {
			_chosen = chosen;
			toggleButtons();
		}
	}

private:
	int resizeGetHeight(int width) override {
		return S(66);
	}
	void resizeEvent(QResizeEvent *e) override {
		auto right = width() - S(24);
		for (const auto pill : { _main, _quiet }) {
			if (pill) {
				right -= pill->width();
				pill->move(right, (height() - pill->height()) / 2);
				right -= S(4);
			}
		}
		_buttonsLeft = right;
	}
	void enterEventHook(QEnterEvent *e) override {
		_inside = true;
		toggleButtons();
		return AbstractButton::enterEventHook(e);
	}
	void leaveEventHook(QEvent *e) override {
		_inside = false;
		toggleButtons();
		return AbstractButton::leaveEventHook(e);
	}
	void toggleButtons() {
		for (const auto pill : { _main, _quiet }) {
			if (pill) {
				pill->setVisible(_inside);
			}
		}
		update();
	}
	void paintEvent(QPaintEvent *e) override {
		auto p = Painter(this);
		if (_inside || _chosen) {
			auto hq = PainterHighQualityEnabler(p);
			p.setPen(Qt::NoPen);
			p.setBrush(_inside ? Soft(0.1) : Soft(0.06));
			p.drawRoundedRect(
				rect().marginsRemoved({ S(12), 0, S(12), 0 }),
				S(14),
				S(14));
		}
		const auto photo = S(44);
		const auto top = (height() - photo) / 2;
		if (_hidden) {
			ChatLock::PaintUserpic(p, S(24), top, photo);
		} else {
			_data.peer->paintUserpicLeft(
				p,
				_view,
				S(24),
				top,
				width(),
				photo);
		}
		const auto left = S(24) + photo + S(14);
		auto right = _inside ? _buttonsLeft : (width() - S(24));
		if (!_inside) {
			const auto &font = st::normalFont;
			const auto w = font->width(_data.right);
			p.setFont(font);
			p.setPen(_data.late
				? (st::windowBg->c.lightness() < 128
					? QColor(0xFF, 0xAB, 0x7A)
					: QColor(0xC0, 0x5A, 0x1E))
				: st::windowSubTextFg->c);
			p.drawText(
				right - w,
				(height() - font->height) / 2 + font->ascent,
				_data.right);
			right -= w;
		}
		const auto available = right - S(12) - left;
		const auto &name = st::semiboldFont;
		const auto &text = st::normalFont;
		const auto y = (height() - name->height - text->height - S(2)) / 2;
		p.setFont(name);
		p.setPen(st::windowFg);
		p.drawText(left, y + name->ascent, name->elided(_name, available));
		p.setFont(text);
		p.setPen(st::windowSubTextFg);
		p.drawText(
			left,
			y + name->height + S(2) + text->ascent,
			text->elided(_data.text, available));
	}

	const RowData _data;
	const bool _hidden = false;
	const QString _name;
	Ui::PeerUserpicView _view;
	Pill *_quiet = nullptr;
	Pill *_main = nullptr;
	int _buttonsLeft = 0;
	bool _inside = false;
	bool _chosen = false;

};

struct BoxParts {
	not_null<Ui::FlatLabel*> title;
	not_null<Ui::FlatLabel*> about;
	not_null<Ui::VerticalLayout*> rows;
};

[[nodiscard]] BoxParts SetupBox(not_null<Ui::GenericBox*> box) {
	box->setNoContentMargin(true);
	box->setStyle(st::localAutomationBox);
	box->setWidth(CardWidth(box));
	box->addTopButton(st::boxTitleClose, [=] { box->closeBox(); });
	const auto title = box->addRow(
		object_ptr<Ui::FlatLabel>(box, QString(), st::boxTitle),
		QMargins(S(24), S(20), S(64), S(2)));
	const auto about = box->addRow(
		object_ptr<Ui::FlatLabel>(box, QString(), st::defaultSubTextLabel),
		QMargins(S(24), 0, S(24), S(12)),
		style::al_justify);
	const auto rows = box->addRow(
		object_ptr<Ui::VerticalLayout>(box),
		QMargins(0, 0, 0, S(12)));
	return { title, about, rows };
}

class SendButton final : public Ui::AbstractButton {
public:
	explicit SendButton(QWidget *parent) : AbstractButton(parent) {
		resize(S(36), S(36));
		setAccessibleName(tr::lng_send_button(tr::now));
	}

private:
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(st::activeButtonBg);
		p.drawRoundedRect(rect(), S(11), S(11));
		auto pen = QPen(st::activeButtonFg->c, S(2));
		pen.setCapStyle(Qt::RoundCap);
		pen.setJoinStyle(Qt::RoundJoin);
		p.setPen(pen);
		const auto c = QRectF(rect()).center();
		p.drawLine(c + QPointF(0, S(7)), c - QPointF(0, S(7)));
		p.drawPolyline(QPolygonF({
			c + QPointF(-S(6), -S(1)),
			c - QPointF(0, S(7)),
			c + QPointF(S(6), -S(1)) }));
	}

};

void WaitingBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	struct State {
		base::flat_map<not_null<PeerData*>, not_null<Row*>> rows;
		PeerData *chosen = nullptr;
		rpl::variable<QString> placeholder;
	};
	const auto state = box->lifetime().make_state<State>();
	const auto parts = SetupBox(box);

	const auto bar = box->setPinnedToBottomContent(
		object_ptr<Ui::RpWidget>(box));
	const auto field = Ui::CreateChild<Ui::InputField>(
		bar.get(),
		st::defaultMultiSelectSearchField,
		Ui::InputField::Mode::SingleLine,
		state->placeholder.value());
	field->setMaxLength(kTextLimit);
	const auto send = Ui::CreateChild<SendButton>(bar.get());
	bar->resize(bar->width(), S(60));
	bar->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(bar);
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(Soft(0.1));
		p.drawRoundedRect(
			bar->rect().marginsRemoved({ S(24), S(4), S(24), S(8) }),
			S(14),
			S(14));
	}, bar->lifetime());
	bar->widthValue() | rpl::on_next([=](int width) {
		const auto center = S(4) + S(24);
		send->move(width - S(24) - S(6) - send->width(), center - S(18));
		field->resizeToWidth(send->x() - S(40) - S(10));
		field->move(S(40), center - field->height() / 2);
	}, bar->lifetime());

	// On the right of the text, or below it in a narrow window.
	const auto holder = box->verticalLayout();
	const auto readAll = Ui::CreateChild<Pill>(
		holder.get(),
		u"Mark all as read"_q,
		true);
	parts.about->geometryValue() | rpl::on_next([=](QRect geometry) {
		readAll->move(
			holder->width() - S(24) - readAll->width(),
			geometry.y() + geometry.height() - readAll->height() + S(4));
	}, readAll->lifetime());
	readAll->setClickedCallback([=] {
		const auto items = CollectWaiting(&controller->session());
		auto &all = Get();
		for (const auto &item : items) {
			const auto history = item->history();
			all.done[IdOf(history->peer)] = item->id.bare;
			MarkAsReadMenu::MarkAsReadThread(history);
		}
		Save(all);
		crl::on_main([] {
			Get().waitingChanges.fire({});
		});
		controller->showToast((items.size() == 1)
			? u"1 chat is marked as read."_q
			: (QString::number(items.size())
				+ u" chats are marked as read."_q));
	});

	const auto choose = [=](PeerData *peer) {
		if (state->chosen) {
			const auto i = state->rows.find(state->chosen);
			if (i != end(state->rows)) {
				i->second->setChosen(false);
			}
		}
		if (state->chosen != peer) {
			// Never send the text to another person.
			field->clear();
		}
		state->chosen = peer;
		if (peer) {
			state->rows.find(peer)->second->setChosen(true);
			state->placeholder = u"Reply to "_q
				+ peer->shortName()
				+ u"..."_q;
		}
		bar->setVisible(peer != nullptr);
	};
	const auto rebuild = [=] {
		const auto items = CollectWaiting(&controller->session());
		const auto was = state->chosen;
		state->rows.clear();
		parts.rows->clear();
		auto found = false;
		for (const auto &item : items) {
			const auto peer = item->history()->peer;
			const auto id = item->id;
			const auto row = parts.rows->add(object_ptr<Row>(
				parts.rows,
				RowData{
					.peer = peer,
					.text = item->inReplyText().text.simplified(),
					.right = AgoText(item->date()),
					.late = (base::unixtime::now() - item->date() >= kDay),
					.quiet = u"No reply needed"_q,
					.quietClick = [=] {
						Get().done[IdOf(peer)] = id.bare;
						Save(Get());
						crl::on_main([] {
							Get().waitingChanges.fire({});
						});
					},
					.main = u"Reply"_q,
					.mainClick = [=] {
						choose(peer);
						field->setFocus();
					},
					.open = [=] {
						controller->showPeerHistory(peer);
					},
				}));
			state->rows.emplace(peer, row);
			found = found || (peer == was);
		}
		const auto count = int(items.size());
		parts.title->setText(!count
			? u"Nobody is waiting for you"_q
			: (count == 1)
			? u"1 person is waiting for you"_q
			: (QString::number(count) + u" people are waiting for you"_q));
		parts.about->setText(!count
			? u"You answered everyone from the last 30 days."_q
			: (CardWidth(box) < S(480))
			? u"You did not answer yet."_q
			: u"They wrote last and you did not answer yet."_q);
		readAll->setVisible(count > 0);
		readAll->raise();
		choose(found
			? was
			: count
			? items.front()->history()->peer.get()
			: nullptr);
		parts.rows->resizeToWidth(box->width());
	};
	const auto submit = [=] {
		const auto text = field->getTextWithTags();
		const auto peer = state->chosen;
		if (!peer || text.text.trimmed().isEmpty()) {
			field->setFocus();
			return;
		}
		const auto history = peer->owner().history(peer);
		if (!WaitingItem(history)) {
			rebuild();
			return;
		}
		auto message = Api::MessageToSend(Api::SendAction(history));
		message.action.clearDraft = false;
		message.textWithTags = text;
		field->clear();
		peer->session().api().sendMessage(std::move(message));
		ScheduleRecount();
	};
	send->setClickedCallback(submit);
	field->submits() | rpl::on_next([=] { submit(); }, field->lifetime());

	rebuild();
	Get().waitingChanges.events() | rpl::on_next([=] {
		rebuild();
	}, box->lifetime());
	box->setFocusCallback([=] {
		if (!bar->isHidden()) {
			field->setFocusFast();
		}
	});
}

void SnoozedBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	const auto parts = SetupBox(box);
	parts.title->setText(u"Snoozed chats"_q);
	parts.about->setText(
		u"They are hidden from your list and come back by themselves."_q);
	const auto rebuild = [=] {
		parts.rows->clear();
		auto list = std::vector<std::pair<TimeId, Id>>();
		const auto account = controller->session().userId().bare;
		for (const auto &[id, till] : Get().snoozed) {
			if (id.first == account) {
				list.push_back({ till, id });
			}
		}
		if (list.empty()) {
			box->closeBox();
			return;
		}
		ranges::sort(list);
		for (const auto &[till, id] : list) {
			const auto peer = controller->session().data().peerLoaded(
				PeerId(PeerIdHelper{ id.second }));
			if (!peer) {
				continue;
			}
			parts.rows->add(object_ptr<Row>(parts.rows, RowData{
				.peer = peer,
				.text = u"Comes back "_q
					+ (QDate::currentDate()
							== base::unixtime::parse(till).date()
						? u"today, "_q
						: QString())
					+ WhenText(till),
				.main = u"Bring back now"_q,
				.mainClick = [=, id = id] {
					crl::on_main([=] { BringBack(id); });
				},
				.open = [=] { controller->showPeerHistory(peer); },
			}));
		}
		parts.rows->resizeToWidth(box->width());
	};
	rebuild();
	Get().snoozedChanges.events() | rpl::on_next([=] {
		rebuild();
	}, box->lifetime());
}

void PaintWaitingIcon(QPainter &p, QRectF r) {
	const auto u = r.width() / 24.;
	auto path = QPainterPath();
	path.moveTo(r.x() + 10 * u, r.y() + 5.5 * u);
	path.lineTo(r.x() + 4 * u, r.y() + 11.5 * u);
	path.lineTo(r.x() + 10 * u, r.y() + 17.5 * u);
	p.drawPath(path);
	path = QPainterPath();
	path.moveTo(r.x() + 4.5 * u, r.y() + 11.5 * u);
	path.lineTo(r.x() + 13 * u, r.y() + 11.5 * u);
	path.cubicTo(
		r.x() + 18 * u, r.y() + 11.5 * u,
		r.x() + 20 * u, r.y() + 14.5 * u,
		r.x() + 20 * u, r.y() + 19 * u);
	p.drawPath(path);
}

void PaintSnoozedIcon(QPainter &p, QRectF r) {
	const auto u = r.width() / 24.;
	const auto c = r.center();
	p.drawEllipse(c, 8.2 * u, 8.2 * u);
	auto path = QPainterPath();
	path.moveTo(c.x(), c.y() - 4.6 * u);
	path.lineTo(c.x(), c.y());
	path.lineTo(c.x() + 3.4 * u, c.y() + 2.2 * u);
	p.drawPath(path);
}

} // namespace

void Attach(not_null<Window::SessionController*> controller) {
	auto &state = Get();
	if (!state.check) {
		state.check = std::make_unique<base::Timer>([] {
			if (Core::IsAppLaunched() && !Core::Quitting()) {
				CheckSnoozed();
			}
		});
		state.check->callEach(kCheckEach);
		state.recount = std::make_unique<base::Timer>([] {
			Get().waitingChanges.fire({});
		});
	}
	controller->session().data().chatListEntryRefreshes(
	) | rpl::filter([](const Data::Session::ChatListEntryRefresh &event) {
		const auto history = event.key.history();
		return history && history->peer->isUser();
	}) | rpl::on_next([] {
		ScheduleRecount();
	}, controller->lifetime());
}

bool Snoozed(not_null<const PeerData*> peer) {
	const auto &map = Get().snoozed;
	return !map.empty() && map.contains(IdOf(peer));
}

TimeId BackAt(not_null<const PeerData*> peer) {
	const auto &map = Get().back;
	if (map.empty()) {
		return 0;
	}
	const auto i = map.find(IdOf(peer));
	return (i != end(map)) ? i->second : 0;
}

void Snooze(
		not_null<Window::SessionController*> controller,
		not_null<History*> history,
		TimeId till) {
	const auto peer = history->peer;
	if (history->isPinnedDialog(FilterId())) {
		controller->showToast(u"Unpin this chat first, then snooze it."_q);
		return;
	}
	auto &state = Get();
	state.snoozed[IdOf(peer)] = till;
	state.back.remove(IdOf(peer));
	Save(state);
	Core::App().notifications().clearFromHistory(history);
	const auto content = controller->content();
	if (content->sideChatPeer() == peer) {
		content->closeSideChat();
	}
	if (controller->activeChatCurrent().peer() == peer
		&& controller->windowId().hasChatsList()) {
		controller->clearSectionStack();
	}
	history->updateChatListExistence();
	state.snoozedChanges.fire({});
	ScheduleRecount();
	controller->showToast(
		NameOf(peer) + u" is hidden until "_q + WhenText(till) + '.');
}

void FillSnoozeMenu(
		not_null<Window::SessionController*> controller,
		not_null<History*> history,
		const Ui::Menu::MenuCallback &addAction) {
	addAction(Ui::Menu::MenuCallback::Args{
		.text = u"Snooze"_q,
		.handler = nullptr,
		.icon = &st::menuIconSchedule,
		.fillSubmenu = [=](not_null<Ui::PopupMenu*> menu) {
			const auto add = [&](
					const QString &text,
					TimeId till,
					const style::icon &icon) {
				menu->addAction(text + '\t' + TimeText(till), [=] {
					Snooze(controller, history, till);
				}, &icon);
			};
			const auto now = QDateTime::currentDateTime();
			const auto today = now.date();
			if (now.time().hour() < 19) {
				add(u"Tonight"_q, At(today, 20), st::menuIconMute);
			} else {
				add(
					u"In 3 hours"_q,
					base::unixtime::now() + 3 * 3600,
					st::menuIconMute);
			}
			add(u"Tomorrow"_q, At(today.addDays(1), 9), st::menuIconSchedule);
			const auto monday = today.addDays(8 - today.dayOfWeek());
			if (monday != today.addDays(1)) {
				add(u"Monday"_q, At(monday, 9), st::menuIconSchedule);
			}
			menu->addAction(u"Pick a time..."_q, [=] {
				controller->show(Box([=](not_null<Ui::GenericBox*> box) {
					Ui::ChooseDateTimeBox(box, {
						.title = rpl::single(u"Snooze until"_q),
						.submit = rpl::single(u"Snooze"_q),
						.done = [=](TimeId till) {
							box->closeBox();
							Snooze(controller, history, till);
						},
						.min = [] { return base::unixtime::now() + 60; },
						.time = base::unixtime::now() + 3600,
					});
				}));
			}, &st::menuIconEdit);
		},
	});
}

rpl::producer<int> SnoozedCount(not_null<Main::Session*> session) {
	const auto account = session->userId().bare;
	return rpl::single(
		rpl::empty
	) | rpl::then(Get().snoozedChanges.events()) | rpl::map([=] {
		return int(ranges::count_if(Get().snoozed, [&](const auto &pair) {
			return pair.first.first == account;
		}));
	}) | rpl::distinct_until_changed();
}

rpl::producer<int> WaitingCount(not_null<Main::Session*> session) {
	return rpl::single(
		rpl::empty
	) | rpl::then(Get().waitingChanges.events()) | rpl::map([=] {
		return int(CollectWaiting(session).size());
	}) | rpl::distinct_until_changed();
}

void ShowSnoozed(not_null<Window::SessionController*> controller) {
	controller->show(Box(SnoozedBox, controller));
}

void ShowWaiting(not_null<Window::SessionController*> controller) {
	controller->show(Box(WaitingBox, controller));
}

object_ptr<Ui::VerticalLayout> MakeRailButtons(
		not_null<Ui::RpWidget*> parent,
		not_null<Window::SessionController*> controller,
		const style::SideBarButton &st,
		bool showIcon,
		bool showText) {
	auto result = object_ptr<Ui::VerticalLayout>(parent);
	const auto raw = result.data();
	const auto add = [&](
			const QString &text,
			Fn<void(QPainter&, QRectF)> icon,
			rpl::producer<int> count,
			rpl::producer<bool> always,
			Fn<void()> click) {
		const auto wrap = raw->add(
			object_ptr<Ui::SlideWrap<Ui::SideBarButton>>(
				raw,
				object_ptr<Ui::SideBarButton>(raw, tr::marked(text), st)));
		const auto button = wrap->entity();
		button->setShowIcon(showIcon);
		button->setShowText(showText);
		// Only for the size, the picture is painted below.
		const auto &icons = Ui::LookupFilterIcon(Ui::FilterIcon::Edit);
		button->setIconOverride(icons.normal, icons.active);
		button->setIconPainter([=](QPainter &p, QRect r, QColor color) {
			auto hq = PainterHighQualityEnabler(p);
			auto pen = QPen(color, 1.9 * r.width() / 24.);
			pen.setCapStyle(Qt::RoundCap);
			pen.setJoinStyle(Qt::RoundJoin);
			p.setPen(pen);
			p.setBrush(Qt::NoBrush);
			icon(p, QRectF(r));
			return true;
		});
		button->setClickedCallback(std::move(click));
		rpl::combine(
			std::move(count),
			std::move(always)
		) | rpl::on_next([=](int count, bool shown) {
			button->setBadge(
				count ? QString::number(std::min(count, 99)) : QString(),
				false);
			wrap->toggle(shown, anim::type::normal);
		}, button->lifetime());
		wrap->finishAnimating();
	};
	add(
		u"Waiting"_q,
		PaintWaitingIcon,
		WaitingCount(&controller->session()),
		Features::Get().waiting.value(),
		[=] { ShowWaiting(controller); });
	add(
		u"Snoozed"_q,
		PaintSnoozedIcon,
		SnoozedCount(&controller->session()),
		SnoozedCount(
			&controller->session()
		) | rpl::map(rpl::mappers::_1 > 0),
		[=] { ShowSnoozed(controller); });
	return result;
}

} // namespace Ayra::Later
