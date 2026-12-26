// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "ayra/ui/settings/settings_ayra.h"

#include "lang_auto.h"
#include "ayra/ui/settings/ayra_builder.h"
#include "ayra/ui/settings/ayra_info_switch.h"
#include "ayra/ui/settings/settings_ayra_utils.h"
#include "ayra/ui/settings/settings_main.h"
#include "ayra/ui/ayra_ghost.h"
#include "ayra/ui/ayra_userpic.h"
#include "ayra/ayra_features.h"
#include "ayra/ayra_settings.h"
#include "base/unixtime.h"
#include "boxes/peer_list_box.h"
#include "core/application.h"
#include "data/data_user.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "ui/boxes/choose_date_time.h"
#include "ui/boxes/single_choice_box.h"
#include "ui/text/text.h"
#include "ui/widgets/menu/menu_item_base.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/popup_menu.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/painter.h"
#include "ui/vertical_list.h"
#include "window/window_session_controller.h"

#include "styles/style_ayra_icons.h"
#include "styles/style_ayra_styles.h"
#include "styles/style_chat.h"
#include "styles/style_chat_helpers.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_window.h"

namespace Settings {

using namespace Builder;
using namespace AyraBuilder;

namespace {

struct GhostPickerState {
	rpl::variable<uint64> selectedUserId;
	base::unique_qptr<Ui::PopupMenu> menu;
	Ui::LinkButton *pickerButton = nullptr;
};

struct AccountUserpicGeometry {
	QRect outer;
	QRect inner;
};

[[nodiscard]] AccountUserpicGeometry AccountUserpic(int height) {
	const auto line = st::mainMenuAccountLine;
	const auto skip = 2 * line + st::lineWidth;
	const auto full = st::mainMenuAccountSize + 2 * skip;
	const auto outer = QRect(
		st::defaultWhoRead.photoLeft
			+ (st::defaultWhoRead.photoSize - full) / 2,
		(height - full) / 2,
		full,
		full);
	return {
		.outer = outer,
		.inner = QRect(
			outer.x() + skip,
			outer.y() + skip,
			st::mainMenuAccountSize,
			st::mainMenuAccountSize),
	};
}

void PaintAccountOutline(Painter &p, QRect outer) {
	const auto line = st::mainMenuAccountLine;
	const auto shift = st::lineWidth + (line * 0.5);
	const auto rect = QRectF(outer).marginsRemoved(QMarginsF(
		shift,
		shift,
		shift,
		shift));
	auto hq = PainterHighQualityEnabler(p);
	auto pen = st::windowBgActive->p;
	pen.setWidthF(line);
	p.setPen(pen);
	p.setBrush(Qt::NoBrush);
	AyraUserpic::PaintShape(p, rect);
}

class AccountAction final : public Ui::Menu::ItemBase {
public:
	AccountAction(
		not_null<Ui::Menu::Menu*> parent,
		const style::Menu &st,
		UserData *user,
		bool active,
		Fn<void()> callback);

protected:
	int contentHeight() const override;

private:
	void paint(Painter &&p);

	UserData *_user = nullptr;
	mutable Ui::PeerUserpicView _userpicView;
	const bool _active = false;
	const style::Menu &_st;
	Ui::Text::String _text;
	const int _height = 0;

};

class GlobalAction final : public Ui::Menu::ItemBase {
public:
	GlobalAction(
		not_null<Ui::Menu::Menu*> parent,
		const style::Menu &st,
		const QString &text,
		bool active,
		Fn<void()> callback);

protected:
	int contentHeight() const override;

private:
	void paint(Painter &&p);

	const bool _active = false;
	const style::Menu &_st;
	Ui::Text::String _text;
	const int _height = 0;

};

AccountAction::AccountAction(
		not_null<Ui::Menu::Menu*> parent,
		const style::Menu &st,
		UserData *user,
		bool active,
		Fn<void()> callback)
: ItemBase(parent, st)
, _user(user)
, _active(active)
, _st(st)
, _height(st::defaultWhoRead.photoSkip * 2 + st::defaultWhoRead.photoSize) {
	setAcceptBoth(true);
	fitToMenuWidth();

	_text.setText(_st.itemStyle, user->name());
	const auto goodWidth = st::defaultWhoRead.nameLeft
		+ _text.maxWidth()
		+ _st.itemPadding.right();
	setMinWidth(std::clamp(goodWidth, _st.widthMin, _st.widthMax));

	setActionTriggered(std::move(callback));

	paintRequest(
	) | rpl::on_next([=] {
		paint(Painter(this));
	}, lifetime());

	enableMouseSelecting();
}

int AccountAction::contentHeight() const {
	return _height;
}

void AccountAction::paint(Painter &&p) {
	const auto selected = isSelected();
	paintItemBackground(p, _st, QRect(0, 0, width(), _height), selected);
	if (isEnabled()) {
		paintRipple(p, 0, 0);
	}

	const auto userpic = AccountUserpic(_height);
	_user->paintUserpicLeft(
		p,
		_userpicView,
		userpic.inner.x(),
		userpic.inner.y(),
		width(),
		userpic.inner.width());
	if (_active) {
		PaintAccountOutline(p, userpic.outer);
	}

	p.setPen(selected ? _st.itemFgOver : _st.itemFg);
	_text.drawLeftElided(
		p,
		st::defaultWhoRead.nameLeft,
		(_height - _st.itemStyle.font->height) / 2,
		width() - st::defaultWhoRead.nameLeft - _st.itemPadding.right(),
		width());
}

GlobalAction::GlobalAction(
		not_null<Ui::Menu::Menu*> parent,
		const style::Menu &st,
		const QString &text,
		bool active,
		Fn<void()> callback)
: ItemBase(parent, st)
, _active(active)
, _st(st)
, _height(st::defaultWhoRead.photoSkip * 2 + st::defaultWhoRead.photoSize) {
	setAcceptBoth(true);
	fitToMenuWidth();

	_text.setText(_st.itemStyle, text);
	const auto goodWidth = st::defaultWhoRead.nameLeft
		+ _text.maxWidth()
		+ _st.itemPadding.right();
	setMinWidth(std::clamp(goodWidth, _st.widthMin, _st.widthMax));

	setActionTriggered(std::move(callback));

	paintRequest(
	) | rpl::on_next([=] {
		paint(Painter(this));
	}, lifetime());

	enableMouseSelecting();
}

int GlobalAction::contentHeight() const {
	return _height;
}

void GlobalAction::paint(Painter &&p) {
	const auto selected = isSelected();
	paintItemBackground(p, _st, QRect(0, 0, width(), _height), selected);
	if (isEnabled()) {
		paintRipple(p, 0, 0);
	}

	const auto userpic = AccountUserpic(_height);
	{
		auto hq = PainterHighQualityEnabler(p);
		const auto rect = QRectF(userpic.inner);
		auto gradient = QLinearGradient(rect.topLeft(), rect.bottomLeft());
		gradient.setStops({
			{ 0., st::historyPeer5UserpicBg->c },
			{ 1., st::historyPeer5UserpicBg2->c },
		});
		p.setPen(Qt::NoPen);
		p.setBrush(gradient);
		AyraUserpic::PaintShape(p, rect);
	}
	{
		auto hq = PainterHighQualityEnabler(p);
		p.drawImage(
			userpic.inner,
			st::ayraGhostModeGlobalIcon.instance(st::historyPeerUserpicFg->c));
	}
	if (_active) {
		PaintAccountOutline(p, userpic.outer);
	}

	p.setPen(selected ? _st.itemFgOver : _st.itemFg);
	_text.drawLeftElided(
		p,
		st::defaultWhoRead.nameLeft,
		(_height - _st.itemStyle.font->height) / 2,
		width() - st::defaultWhoRead.nameLeft - _st.itemPadding.right(),
		width());
}

QString GetAccountName(uint64 userId) {
	for (const auto &account : Core::App().domain().orderedAccounts()) {
		if (account->sessionExists()
			&& account->session().userId().bare == userId) {
			return account->session().user()->name();
		}
	}
	return u"Unknown"_q;
}

QString PickerLabel(uint64 userId) {
	return (userId == 0)
		? tr::ayra_GhostModeGlobalSettings(tr::now)
		: GetAccountName(userId);
}

void SelectGhostProfile(
		not_null<Window::SessionController*> controller,
		not_null<GhostPickerState*> state,
		uint64 userId) {
	if (state->selectedUserId.current() == userId) {
		return;
	}

	const auto wasGlobal = (state->selectedUserId.current() == 0);
	const auto nowGlobal = (userId == 0);

	AyraSettings::getInstance().setUseGlobalGhostMode(nowGlobal);

	state->selectedUserId = userId;

	state->pickerButton->setText(PickerLabel(userId));

	if (wasGlobal != nowGlobal) {
		controller->showToast(nowGlobal
			? tr::ayra_GhostModeSwitchedToGlobalSettings(tr::now)
			: tr::ayra_GhostModeSwitchedToIndividualSettings(tr::now));
	}
}

using Highlights = HighlightRegistry*;
using Ghost = GhostModeAccountSettings;

[[nodiscard]] uint64 KeyOf(not_null<GhostPickerState*> state) {
	return state->selectedUserId.current();
}

template <typename Producer>
[[nodiscard]] auto ForAccount(
		not_null<GhostPickerState*> state,
		Producer &&producer) {
	return state->selectedUserId.value(
	) | rpl::map(
		std::forward<Producer>(producer)
	) | rpl::flatten_latest();
}

not_null<Ui::RpWidget*> AddRow(
		not_null<Ui::VerticalLayout*> container,
		Highlights highlights,
		InfoSwitchArgs &&args) {
	const auto id = args.id;
	const auto row = AddInfoSwitch(container, std::move(args));
	if (highlights && !id.isEmpty()) {
		highlights->push_back(
			std::make_pair(id, HighlightEntry{ row.get(), {} }));
	}
	return row;
}

void SetupModes(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller,
		not_null<GhostPickerState*> state,
		Highlights highlights) {
	namespace G = Ayra::Ghost;
	const auto add = [&](
			G::Mode mode,
			const QString &id,
			const QString &title,
			const QString &about) {
		AddRow(container, highlights, {
			.id = id,
			.title = title,
			.about = about,
			.checked = ForAccount(state, [=](uint64 key) {
				return G::ModeValue(key) | rpl::map([=](G::Mode now) {
					return (now == mode);
				});
			}),
			.change = [=](bool) {
				if (!G::SetMode(KeyOf(state), mode)) {
					controller->showToast(
						u"Change the switches below to make your own mix."_q);
				}
			},
			.radio = true,
		});
	};
	add(
		G::Mode::Off,
		QString(),
		u"Off"_q,
		u"People see when you read, type and are online, as usual."_q);
	add(
		G::Mode::Quiet,
		u"ayra/ghostModeQuiet"_q,
		u"Quiet"_q,
		u"Hides that you read messages and that you are typing."_q);
	add(
		G::Mode::Full,
		u"ayra/ghostModeToggle"_q,
		u"Full ghost"_q,
		u"Hides everything: reading, typing, stories and being online."_q);
	add(
		G::Mode::Custom,
		QString(),
		u"My own mix"_q,
		u"You choose with the switches below."_q);
	AddSkip(container);
	AddDividerText(container, rpl::single(
		u"Press "_q
		+ u"Ctrl + Shift + G"_q
		+ u" anywhere in the app to turn full ghost on or off. This works"
			" only in AyraGram: reading on your phone still tells people."_q));
	AddSkip(container);
}

void SetupSwitches(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller,
		not_null<GhostPickerState*> state,
		Highlights highlights) {
	AddSubsectionTitle(container, rpl::single(u"What is hidden"_q));

	const auto lockedCount = [=] {
		const auto &now = AyraSettings::ghost(KeyOf(state));
		return int(now.sendReadMessagesLocked())
			+ int(now.sendReadStoriesLocked())
			+ int(now.sendOnlinePacketsLocked())
			+ int(now.sendUploadProgressLocked())
			+ int(now.sendOfflinePacketAfterOnlineLocked());
	};
	const auto add = [&](
			const QString &title,
			const QString &about,
			bool inverted,
			rpl::producer<bool> (Ghost::*value)() const,
			void (Ghost::*set)(bool),
			rpl::producer<bool> (Ghost::*locked)() const,
			void (Ghost::*lock)(bool)) {
		AddRow(container, highlights, {
			.title = title,
			.about = about,
			.checked = ForAccount(state, [=](uint64 key) {
				return (AyraSettings::ghost(key).*value)(
				) | rpl::map([=](bool now) { return (now != inverted); });
			}),
			.change = [=](bool now) {
				const auto key = KeyOf(state);
				(AyraSettings::ghost(key).*set)(now != inverted);
				Ayra::Ghost::RememberMix(key);
			},
			.locked = ForAccount(state, [=](uint64 key) {
				return (AyraSettings::ghost(key).*locked)();
			}),
			.lock = [=](bool now) {
				if (now && lockedCount() >= 4) {
					controller->showToast(
						u"Leave at least one switch unlocked."_q);
					return;
				}
				(AyraSettings::ghost(KeyOf(state)).*lock)(now);
				controller->showToast(now
					? u"Locked. Ghost mode will not change this switch."_q
					: u"Unlocked."_q);
			},
		});
	};
	add(
		u"Reading messages"_q,
		u"People don't see that you read their messages."_q,
		true,
		&Ghost::sendReadMessagesValue,
		&Ghost::setSendReadMessages,
		&Ghost::sendReadMessagesLockedValue,
		&Ghost::setSendReadMessagesLocked);
	add(
		u"Typing"_q,
		u"No \"typing...\" while you write, record or send a file."_q,
		true,
		&Ghost::sendUploadProgressValue,
		&Ghost::setSendUploadProgress,
		&Ghost::sendUploadProgressLockedValue,
		&Ghost::setSendUploadProgressLocked);
	add(
		u"Watching stories"_q,
		u"Your name is not added to the list of viewers."_q,
		true,
		&Ghost::sendReadStoriesValue,
		&Ghost::setSendReadStories,
		&Ghost::sendReadStoriesLockedValue,
		&Ghost::setSendReadStoriesLocked);
	add(
		u"Being online"_q,
		u"AyraGram does not tell people that you are online."_q,
		true,
		&Ghost::sendOnlinePacketsValue,
		&Ghost::setSendOnlinePackets,
		&Ghost::sendOnlinePacketsLockedValue,
		&Ghost::setSendOnlinePacketsLocked);
	add(
		u"Go offline at once"_q,
		u"If something shows you online, AyraGram goes offline right"
			" away."_q,
		false,
		&Ghost::sendOfflinePacketAfterOnlineValue,
		&Ghost::setSendOfflinePacketAfterOnline,
		&Ghost::sendOfflinePacketAfterOnlineLockedValue,
		&Ghost::setSendOfflinePacketAfterOnlineLocked);
	AddSkip(container);
	AddDividerText(container, rpl::single(
		u"Click the small lock to keep a switch as it is when you turn ghost"
			" mode on or off."_q));
	AddSkip(container);
}

[[nodiscard]] QString TimerText(uint64 key) {
	const auto till = Ayra::Ghost::TimerTill(key);
	if (!till) {
		return u"Off"_q;
	}
	const auto when = base::unixtime::parse(till);
	const auto time = QLocale().toString(when.time(), QLocale::ShortFormat);
	const auto today = QDate::currentDate();
	return u"Until "_q + ((when.date() == today)
		? time
		: (when.date() == today.addDays(1))
		? (u"tomorrow, "_q + time)
		: (QLocale().toString(when.date(), u"d MMM"_q) + u", "_q + time));
}

void ShowTimerBox(
		not_null<Window::SessionController*> controller,
		uint64 key) {
	const auto start = [=](TimeId till) {
		Ayra::Ghost::StartTimer(key, till);
		controller->showToast(u"Ghost mode is on. "_q + TimerText(key) + '.');
	};
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		auto options = std::vector<QString>{
			u"1 hour"_q,
			u"4 hours"_q,
			u"Until tomorrow morning"_q,
			u"Pick a time..."_q,
		};
		if (Ayra::Ghost::TimerTill(key)) {
			options.push_back(u"Turn the timer off"_q);
		}
		SingleChoiceBox(box, {
			.title = rpl::single(u"Hide me for"_q),
			.options = options,
			.initialSelection = -1,
			.callback = [=](int index) {
				const auto now = base::unixtime::now();
				if (index == 0) {
					start(now + 3600);
				} else if (index == 1) {
					start(now + 4 * 3600);
				} else if (index == 2) {
					start(base::unixtime::serialize(QDateTime(
						QDate::currentDate().addDays(1),
						QTime(8, 0))));
				} else if (index == 3) {
					controller->show(Box([=](not_null<Ui::GenericBox*> box) {
						Ui::ChooseDateTimeBox(box, {
							.title = rpl::single(u"Hide me until"_q),
							.submit = rpl::single(u"Start"_q),
							.done = [=](TimeId till) {
								box->closeBox();
								start(till);
							},
							.min = [] { return base::unixtime::now() + 60; },
							.time = now + 2 * 3600,
						});
					}));
				} else {
					Ayra::Ghost::StopTimer(key);
				}
			},
		});
	}));
}

void SetupTimers(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller,
		not_null<GhostPickerState*> state,
		Highlights highlights) {
	namespace G = Ayra::Ghost;
	AddSubsectionTitle(container, rpl::single(u"Timer"_q));
	const auto timer = AddButtonWithLabel(
		container,
		rpl::single(u"Full ghost for a while"_q),
		rpl::combine(
			state->selectedUserId.value(),
			rpl::single(rpl::empty) | rpl::then(G::Changes())
		) | rpl::map([](uint64 key, const auto &) {
			return TimerText(key);
		}),
		st::settingsButtonNoIcon);
	timer->setClickedCallback([=] {
		ShowTimerBox(controller, KeyOf(state));
	});
	if (highlights) {
		highlights->push_back(std::make_pair(
			u"ayra/ghostTimer"_q,
			HighlightEntry{ timer.get(), {} }));
	}
	const auto enabled = [] {
		return rpl::single(
			rpl::empty
		) | rpl::then(
			G::Changes()
		) | rpl::map([] {
			return G::DailyHours().enabled;
		}) | rpl::distinct_until_changed();
	};
	AddRow(container, highlights, {
		.id = u"ayra/ghostDaily"_q,
		.title = u"Every day"_q,
		.about = u"Full ghost turns on and off by itself at these hours."_q,
		.checked = enabled(),
		.change = [](bool value) {
			auto hours = G::DailyHours();
			hours.enabled = value;
			G::SetDailyHours(hours);
		},
	});
	AddHours(
		container,
		controller,
		enabled(),
		[] { return G::DailyHours().from; },
		[] { return G::DailyHours().till; },
		[](int from, int till) {
			auto hours = G::DailyHours();
			hours.from = from;
			hours.till = till;
			G::SetDailyHours(hours);
		});
	AddSkip(container);
	AddDividerText(container, rpl::single(
		u"When the time is over, your earlier choice comes back. AyraGram has"
			" to be running for this."_q));
	AddSkip(container);
}

void SetupChats(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller,
		Highlights highlights) {
	namespace G = Ayra::Ghost;
	AddSubsectionTitle(container, rpl::single(u"Chats"_q));

	const auto session = &controller->session();
	const auto count = [=](Fn<int()> compute) {
		return rpl::single(
			rpl::empty
		) | rpl::then(G::Changes()) | rpl::map([=] {
			const auto now = compute();
			return now ? QString::number(now) : u"None"_q;
		});
	};
	const auto add = [&](
			const QString &id,
			const QString &title,
			Fn<int()> compute,
			Fn<void()> click) {
		const auto button = AddButtonWithLabel(
			container,
			rpl::single(title),
			count(compute),
			st::settingsButtonNoIcon);
		button->setClickedCallback(click);
		if (highlights) {
			highlights->push_back(
				std::make_pair(id, HighlightEntry{ button.get(), {} }));
		}
	};
	add(
		u"ayra/ghostUntold"_q,
		u"Read but not told"_q,
		[=] { return int(G::UntoldChats(session).size()); },
		[=] { G::ShowUntold(controller); });
	add(
		u"ayra/ghostRules"_q,
		u"Chats with their own rule"_q,
		[=] { return int(G::Rules(session).size()); },
		[=] { G::ShowRules(controller); });
	auto &features = Ayra::Features::Get();
	const auto feature = [&](
			const QString &id,
			const QString &title,
			const QString &about,
			rpl::variable<bool> &field) {
		const auto raw = &field;
		AddRow(container, highlights, {
			.id = id,
			.title = title,
			.about = about,
			.checked = field.value(),
			.change = [=](bool now) { Ayra::Features::Set(*raw, now); },
		});
	};
	feature(
		u"ayra/ghostButton"_q,
		u"Ghost button in chats"_q,
		u"A small ghost at the top of a chat. It is purple when you are"
			" hidden there. Click it to switch."_q,
		features.ghostButton);
	feature(
		u"ayra/ghostWarning"_q,
		u"Warn me before I reply"_q,
		u"Asks first when sending a message would show that you read the chat"
			" or are online."_q,
		features.ghostWarning);
	AddSkip(container);
	AddDividerText(container, rpl::single(
		u"Right-click any chat and choose Ghost Mode to always hide there, or"
			" never. The online status is the same for everyone."_q));
	AddSkip(container);
}

void SetupSending(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller,
		not_null<GhostPickerState*> state,
		Highlights highlights) {
	AddSubsectionTitle(container, rpl::single(u"When you send"_q));
	AddRow(container, highlights, {
		.id = u"ayra/markReadAfterAction"_q,
		.title = u"Send the read tick when I reply"_q,
		.about = u"Also when you react or vote. Without it, people get your"
			" reply but still see their message as unread."_q,
		.checked = ForAccount(state, [](uint64 key) {
			return AyraSettings::ghost(key).markReadAfterActionValue();
		}),
		.change = [=](bool enabled) {
			auto &ghost = AyraSettings::ghost(KeyOf(state));
			ghost.setMarkReadAfterAction(enabled);
			if (enabled) {
				ghost.setUseScheduledMessages(false);
			}
		},
	});
	AddRow(container, highlights, {
		.id = u"ayra/useScheduledMessages"_q,
		.title = u"Send without showing online"_q,
		.about = u"Messages go out about 12 seconds later, files a bit more,"
			" so you don't appear online. Not good for a weak"
			" connection."_q,
		.checked = ForAccount(state, [](uint64 key) {
			return AyraSettings::ghost(key).useScheduledMessagesValue();
		}),
		.change = [=](bool enabled) {
			auto &ghost = AyraSettings::ghost(KeyOf(state));
			ghost.setUseScheduledMessages(enabled);
			if (enabled) {
				ghost.setMarkReadAfterAction(false);
			}
		},
	});
	AddRow(container, highlights, {
		.id = u"ayra/suggestGhostModeBeforeViewingStory"_q,
		.title = u"Ask before I open a story"_q,
		.about = u"Offers to turn ghost mode on, so your name is not in the"
			" list of viewers."_q,
		.checked = ForAccount(state, [](uint64 key) {
			return AyraSettings::ghost(
				key).suggestGhostModeBeforeViewingStoryValue();
		}),
		.change = [=](bool enabled) {
			AyraSettings::ghost(
				KeyOf(state)).setSuggestGhostModeBeforeViewingStory(enabled);
		},
	});

	const auto options = std::vector<QString>{
		tr::ayra_SendWithoutSoundByDefaultNever(tr::now),
		u"In ghost mode"_q,
		tr::ayra_SendWithoutSoundByDefaultAlways(tr::now),
	};
	const auto silent = AddButtonWithLabel(
		container,
		rpl::single(u"Send without sound"_q),
		ForAccount(state, [=](uint64 key) {
			return AyraSettings::ghost(key).sendWithoutSoundValue(
			) | rpl::map([=](SendWithoutSoundOption value) {
				return OptionAt(options, static_cast<int>(value));
			});
		}),
		st::settingsButtonNoIcon);
	if (highlights) {
		highlights->push_back(std::make_pair(
			u"ayra/sendWithoutSound"_q,
			HighlightEntry{ silent.get(), {} }));
	}
	silent->setClickedCallback([=] {
		controller->show(Box([=](not_null<Ui::GenericBox*> box) {
			SingleChoiceBox(box, {
				.title = rpl::single(u"Send without sound"_q),
				.options = options,
				.initialSelection = static_cast<int>(
					AyraSettings::ghost(KeyOf(state)).sendWithoutSound()),
				.callback = [=](int index) {
					AyraSettings::ghost(KeyOf(state)).setSendWithoutSound(
						static_cast<SendWithoutSoundOption>(index));
				},
			});
		}));
	});
	AddSkip(container);
	AddDividerText(container, rpl::single(
		u"Your messages arrive without a sound on the other side."_q));
}

void BuildGhostEssentials(SectionBuilder &builder) {
	builder.add([](const BuildContext &ctx) {
		v::match(ctx, [&](const WidgetContext &wctx) {
			const auto container = wctx.container;
			const auto controller = wctx.controller;

			auto activeCount = 0;
			for (const auto &account : Core::App().domain().orderedAccounts()) {
				if (account->sessionExists()) {
					++activeCount;
				}
			}

			if (activeCount <= 1
				&& !AyraSettings::getInstance().useGlobalGhostMode()) {
				const auto userId = controller->session().userId().bare;
				const auto &src = AyraSettings::ghost(userId);
				auto &dst = AyraSettings::ghost(0);
				dst.setSendReadMessages(src.sendReadMessages());
				dst.setSendReadStories(src.sendReadStories());
				dst.setSendOnlinePackets(src.sendOnlinePackets());
				dst.setSendUploadProgress(src.sendUploadProgress());
				dst.setSendOfflinePacketAfterOnline(src.sendOfflinePacketAfterOnline());
				dst.setMarkReadAfterAction(src.markReadAfterAction());
				dst.setUseScheduledMessages(src.useScheduledMessages());
				dst.setSendWithoutSound(src.sendWithoutSound());
				dst.setSuggestGhostModeBeforeViewingStory(src.suggestGhostModeBeforeViewingStory());
				dst.setSendReadMessagesLocked(src.sendReadMessagesLocked());
				dst.setSendReadStoriesLocked(src.sendReadStoriesLocked());
				dst.setSendOnlinePacketsLocked(src.sendOnlinePacketsLocked());
				dst.setSendUploadProgressLocked(src.sendUploadProgressLocked());
				dst.setSendOfflinePacketAfterOnlineLocked(src.sendOfflinePacketAfterOnlineLocked());
				AyraSettings::getInstance().setUseGlobalGhostMode(true);
			}

			const auto isGlobal = AyraSettings::getInstance().useGlobalGhostMode();
			const auto initialUserId = isGlobal
				? uint64(0)
				: controller->session().userId().bare;

			const auto state = container->lifetime().make_state<GhostPickerState>();
			state->selectedUserId = initialUserId;

			const auto title = AddSubsectionTitle(
				container,
				rpl::single(u"How hidden do you want to be?"_q));

			const auto pickerButton = Ui::CreateChild<Ui::LinkButton>(
				container.get(),
				PickerLabel(initialUserId),
				st::ghostPickerButton);
			state->pickerButton = pickerButton;

			const auto arrow = Ui::CreateChild<Ui::AbstractButton>(
				container.get());
			{
				const auto &icon = st::ghostPickerArrow;
				arrow->resize(icon.size());
				arrow->paintRequest(
				) | rpl::on_next([=, &icon] {
					auto p = QPainter(arrow);
					icon.paint(p, 0, 0, arrow->width());
				}, arrow->lifetime());
			}
			arrow->setCursor(style::cur_pointer);

			const auto showPicker = activeCount > 1;
			pickerButton->setVisible(showPicker);
			arrow->setVisible(showPicker);

			rpl::combine(
				title->geometryValue(),
				container->widthValue(),
				pickerButton->naturalWidthValue()
			) | rpl::on_next([=](QRect r, int width, int natural) {
				const auto space = st::normalFont->spacew / 2;
				pickerButton->resizeToNaturalWidth(width / 2);
				pickerButton->moveToRight(
					st::defaultSubsectionTitlePadding.right()
						+ arrow->width()
						+ space,
					r.y() + (r.height() - pickerButton->height()) / 2,
					width);
				arrow->moveToLeft(
					pickerButton->x() + pickerButton->width() + space,
					r.y() + (r.height() - arrow->height()) / 2);
			}, pickerButton->lifetime());

			SetupModes(container, controller, state, wctx.highlights);
			SetupSwitches(container, controller, state, wctx.highlights);
			SetupTimers(container, controller, state, wctx.highlights);
			SetupChats(container, controller, wctx.highlights);
			SetupSending(container, controller, state, wctx.highlights);

			const auto showMenu = [=] {
				state->menu = base::make_unique_q<Ui::PopupMenu>(
					pickerButton,
					st::defaultPopupMenu);

				state->menu->addAction(
					base::make_unique_q<GlobalAction>(
						state->menu->menu(),
						st::defaultPopupMenu.menu,
						tr::ayra_GhostModeGlobalSettings(tr::now),
						state->selectedUserId.current() == 0,
						[=] { SelectGhostProfile(controller, state, 0); }));

				for (const auto &account : Core::App().domain().orderedAccounts()) {
					if (!account->sessionExists()) {
						continue;
					}
					const auto user = account->session().user();
					const auto id = account->session().userId().bare;
					state->menu->addAction(
						base::make_unique_q<AccountAction>(
							state->menu->menu(),
							st::defaultPopupMenu.menu,
							user,
							state->selectedUserId.current() == id,
							[=] { SelectGhostProfile(controller, state, id); }));
				}

				state->menu->popup(
					pickerButton->mapToGlobal(
						QPoint(pickerButton->width(), pickerButton->height())));
			};
			pickerButton->setClickedCallback(showMenu);
			arrow->setClickedCallback(showMenu);
		}, [&](const SearchContext &sctx) {
			const auto add = [&](
					const QString &id,
					const QString &title,
					QStringList keywords = {}) {
				sctx.entries->push_back({
					.id = id,
					.title = title,
					.keywords = std::move(keywords),
					.section = sctx.sectionId,
				});
			};
			add(u"ayra/ghostModeToggle"_q, u"Full ghost"_q, { u"hide"_q });
			add(u"ayra/ghostModeQuiet"_q, u"Quiet ghost mode"_q);
			add(u"ayra/ghostTimer"_q, u"Ghost mode for a while"_q);
			add(u"ayra/ghostDaily"_q, u"Ghost mode every day"_q);
			add(u"ayra/ghostUntold"_q, u"Read but not told"_q);
			add(u"ayra/ghostRules"_q, u"Ghost rules for chats"_q);
			add(u"ayra/ghostButton"_q, u"Ghost button in chats"_q);
			add(u"ayra/ghostWarning"_q, u"Warn me before I reply"_q);
			add(
				u"ayra/markReadAfterAction"_q,
				u"Send the read tick when I reply"_q);
			add(
				u"ayra/useScheduledMessages"_q,
				u"Send without showing online"_q);
			add(u"ayra/sendWithoutSound"_q, u"Send without sound"_q);
			add(
				u"ayra/suggestGhostModeBeforeViewingStory"_q,
				u"Ask before I open a story"_q);
		});
	});
}

const auto kMeta = BuildHelper({
	.id = AyraGhost::Id(),
	.parentId = AyraMain::Id(),
	.title = u"Ghost Mode"_q,
	.icon = &st::ayraGhostIcon,
}, [](SectionBuilder &builder) {
	builder.addSkip();
	BuildGhostEssentials(builder);
	builder.addSkip();
});

} // namespace

rpl::producer<QString> AyraGhost::title() {
	return rpl::single(u"Ghost Mode"_q);
}

AyraGhost::AyraGhost(
		QWidget *parent,
		not_null<Window::SessionController*> controller)
: Section(parent, controller)
, _controller(controller) {
	setupContent();
}

void AyraGhost::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

Type AyraGhostId() {
	return AyraGhost::Id();
}

} // namespace Settings
