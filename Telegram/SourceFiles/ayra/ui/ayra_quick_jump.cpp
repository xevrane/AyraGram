// AyraGram: go to any chat, setting or action from the keyboard.
#include "ayra/ui/ayra_quick_jump.h"

#include "ayra/ayra_features.h"
#include "ayra/ui/ayra_catch_up.h"
#include "ayra/ui/ayra_chat_lock.h"
#include "ayra/ui/ayra_later.h"
#include "ayra/ui/ayra_list.h"
#include "ayra/ui/ayra_saved.h"
#include "base/event_filter.h"
#include "base/unixtime.h"
#include "boxes/contacts_box.h"
#include "boxes/keys_legend.h"
#include "calls/calls_box_controller.h"
#include "core/application.h"
#include "core/click_handler_types.h"
#include "core/shortcuts.h"
#include "data/data_channel.h"
#include "data/data_chat.h"
#include "data/data_folder.h"
#include "data/data_forum.h"
#include "data/data_peer_values.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "data/notify/data_notify_settings.h"
#include "dialogs/dialogs_indexed_list.h"
#include "dialogs/dialogs_key.h"
#include "dialogs/dialogs_main_list.h"
#include "dialogs/dialogs_row.h"
#include "history/history.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "menu/menu_mark_as_read.h"
#include "settings/settings_builder.h"
#include "ui/boxes/confirm_box.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/text/text_entity.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/wrap/vertical_layout.h"
#include "window/themes/window_theme.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_widgets.h"

#include <QtWidgets/QTextEdit>

namespace Ayra::QuickJump {
namespace {

constexpr auto kRecentKeep = 12;
constexpr auto kRecentShow = 5;
constexpr auto kChatsShow = 6;
constexpr auto kActionsShow = 5;
constexpr auto kSettingsShow = 6;
constexpr auto kPage = 6;

using Controller = not_null<Window::SessionController*>;

struct State {
	std::vector<not_null<PeerData*>> recent; // The newest one is first.
	base::weak_qptr<Ui::BoxContent> box;
};

[[nodiscard]] base::flat_map<
		Window::SessionController*,
		std::unique_ptr<State>> &States() {
	static auto result = base::flat_map<
		Window::SessionController*,
		std::unique_ptr<State>>();
	return result;
}

[[nodiscard]] int S(int value) {
	return style::ConvertScale(value);
}

struct Action {
	const style::icon *icon = nullptr;
	QString title;
	QString text;
	QString words; // Can be found by these too.
	Fn<void()> run;
	bool first = false; // Shown before anything is typed.
};

[[nodiscard]] QStringList Words(const QString &query) {
	return query.simplified().split(' ', Qt::SkipEmptyParts);
}

// Each word should start some word of the text.
[[nodiscard]] bool Fits(const QString &text, const QStringList &words) {
	return ranges::all_of(words, [&](const QString &word) {
		for (auto i = 0;; ++i) {
			i = text.indexOf(word, i, Qt::CaseInsensitive);
			if (i < 0) {
				return false;
			} else if (!i || !text[i - 1].isLetterOrNumber()) {
				return true;
			}
		}
	});
}

[[nodiscard]] QString AboutPeer(not_null<PeerData*> peer) {
	if (peer->isSelf()) {
		return u"Your notes, links and files"_q;
	} else if (const auto user = peer->asUser()) {
		return user->isBot()
			? u"Bot"_q
			: Data::OnlineText(user, base::unixtime::now());
	} else if (const auto chat = peer->asChat()) {
		return (chat->count > 0)
			? CountText(chat->count, u"member"_q)
			: u"Group"_q;
	} else if (const auto channel = peer->asChannel()) {
		const auto count = channel->membersCount();
		return channel->isBroadcast()
			? (count > 0
				? CountText(count, u"subscriber"_q)
				: u"Channel"_q)
			: (count > 0)
			? CountText(count, u"member"_q)
			: u"Group"_q;
	}
	return QString();
}

void OpenPeer(Controller controller, not_null<PeerData*> peer) {
	if (const auto forum = peer->forum()) {
		controller->showForum(forum);
	} else {
		controller->showPeerHistory(peer);
	}
}

[[nodiscard]] std::vector<Action> CollectActions(Controller controller) {
	auto result = std::vector<Action>();
	const auto session = &controller->session();
	const auto owner = &session->data();
	const auto add = [&](Action &&action) {
		result.push_back(std::move(action));
	};
	const auto peer = controller->activeChatCurrent().peer();
	const auto history = peer ? owner->historyLoaded(peer) : nullptr;
	if (history
		&& Features::Get().catchUp.current()
		&& !peer->isSelf()
		&& !peer->isForum()
		&& history->unreadCount() > 0) {
		add({
			&st::menuIconReactions,
			u"Catch me up"_q,
			u"See what you missed in "_q + PeerTitle(peer),
			u"summary missed unread"_q,
			[=] { CatchUp::Show(controller, history); },
			true,
		});
	}
	if (Features::Get().waiting.current()) add({
		&st::menuIconReply,
		u"Waiting for you"_q,
		u"People you did not answer yet"_q,
		u"reply answer"_q,
		[=] { Later::ShowWaiting(controller); },
		true,
	});
	const auto night = Window::Theme::IsNightMode();
	add({
		&st::menuIconNightMode,
		night ? u"Light mode"_q : u"Dark mode"_q,
		u"Change how AyraGram looks"_q,
		u"theme night day dark light"_q,
		[=] {
			Window::Theme::ToggleNightModeWithConfirmation(
				&controller->window(),
				[] {
					Window::Theme::ToggleNightMode();
					Window::Theme::KeepApplied();
				});
		},
		true,
	});
	add({
		&st::menuIconMarkRead,
		u"Mark all chats as read"_q,
		u"Clears every new message count"_q,
		u"clear unread"_q,
		[=] {
			controller->show(Ui::MakeConfirmBox({
				.text = u"Mark all your chats as read?"_q,
				.confirmed = [=](Fn<void()> close) {
					close();
					const auto muted = MarkAsReadMenu::MarkAsReadMuted::Include;
					MarkAsReadMenu::MarkAsReadChatList(owner->chatsList(), muted);
					if (const auto folder = owner->folderLoaded(
							Data::Folder::kId)) {
						MarkAsReadMenu::MarkAsReadChatList(
							folder->chatsList(),
							muted);
					}
				},
				.confirmText = u"Mark as read"_q,
			}));
		},
	});
	if (peer && !peer->isSelf()) {
		const auto name = PeerTitle(peer);
		const auto muted = owner->notifySettings().isMuted(peer);
		add({
			muted ? &st::menuIconUnmute : &st::menuIconMute,
			muted ? u"Unmute this chat"_q : u"Mute this chat"_q,
			name,
			u"sound silent notifications"_q,
			[=] {
				owner->notifySettings().update(peer, muted
					? Data::MuteValue{ .unmute = true }
					: Data::MuteValue{ .forever = true });
				controller->showToast(muted
					? (name + u" can make a sound again."_q)
					: (name + u" is muted."_q));
			},
		});
		const auto locked = ChatLock::Locked(peer);
		add({
			&st::menuIconLock,
			locked ? u"Remove lock"_q : u"Lock this chat"_q,
			name,
			u"pin hide password"_q,
			[=] {
				if (locked) {
					ChatLock::RemoveLock(controller, peer);
				} else {
					ChatLock::Lock(controller, peer);
				}
			},
		});
	}
	add({
		&st::menuIconSchedule,
		u"Snoozed chats"_q,
		u"Chats that come back later"_q,
		u"later hidden"_q,
		[=] { Later::ShowSnoozed(controller); },
	});
	const auto saved = [&](
			const style::icon &icon,
			const QString &title,
			const QString &words,
			MessageKind kind) {
		add({
			&icon,
			title,
			u"In Saved Messages"_q,
			words,
			[=] { Saved::Open(controller, kind); },
		});
	};
	saved(
		st::menuIconLink,
		u"Saved links"_q,
		u"links saved"_q,
		MessageKind::Links);
	saved(
		st::menuIconPhoto,
		u"Saved photos"_q,
		u"photos pictures videos saved"_q,
		MessageKind::Photos);
	saved(
		st::menuIconFile,
		u"Saved files"_q,
		u"files documents saved"_q,
		MessageKind::Files);
	saved(
		st::menuIconChatBubble,
		u"Saved notes"_q,
		u"notes text saved"_q,
		MessageKind::Notes);
	add({
		&st::menuIconUserShow,
		tr::lng_menu_contacts(tr::now),
		u"People you know"_q,
		u"contacts people"_q,
		[=] { controller->show(PrepareContactsBox(controller)); },
	});
	add({
		&st::menuIconPhone,
		tr::lng_menu_calls(tr::now),
		u"Your last calls"_q,
		u"calls phone"_q,
		[=] { ::Calls::ShowCallsBox(controller); },
	});
	const auto archive = owner->folderLoaded(Data::Folder::kId);
	if (archive && !archive->chatsList()->empty()) {
		add({
			&st::menuIconArchive,
			tr::lng_archived_name(tr::now),
			u"Chats you put away"_q,
			u"archive hidden"_q,
			[=] { controller->openFolder(archive); },
		});
	}
	add({
		&st::menuIconGroups,
		tr::lng_create_group_title(tr::now),
		u"Make a group"_q,
		u"new create group"_q,
		[=] { controller->showNewGroup(); },
	});
	add({
		&st::menuIconChannel,
		tr::lng_create_channel_title(tr::now),
		u"Make a channel"_q,
		u"new create channel"_q,
		[=] { controller->showNewChannel(); },
	});
	add({
		&st::menuIconInvite,
		tr::lng_profile_add_contact(tr::now),
		u"Add somebody by phone number"_q,
		u"new add contact"_q,
		[=] { controller->showAddContact(); },
	});
	add({
		&st::menuIconSettings,
		tr::lng_menu_settings(tr::now),
		u"All settings"_q,
		u"settings options preferences"_q,
		[=] { controller->showSettings(); },
	});
	add({
		&st::menuIconShortcut,
		u"Keyboard shortcuts"_q,
		u"All the keys you can use"_q,
		u"keys hotkeys help"_q,
		[=] { ShowKeysLegend(&controller->window()); },
	});
	return result;
}

struct SettingEntry {
	Settings::Builder::SearchEntry entry;
	QString path;
	QString words;
};

[[nodiscard]] std::vector<SettingEntry> CollectSettings(
		Controller controller) {
	const auto &registry = Settings::Builder::SearchRegistry::Instance();
	auto result = std::vector<SettingEntry>();
	auto seen = base::flat_set<QString>();
	for (auto &entry : registry.collectAll(&controller->session())) {
		const auto path = registry.sectionPath(
			entry.section,
			entry.id.isEmpty());
		if (entry.title.isEmpty()
			|| !seen.emplace(entry.title + '\n' + path).second) {
			continue;
		}
		const auto words = entry.keywords.join(' ');
		result.push_back({ std::move(entry), path, words });
	}
	return result;
}

void OpenSetting(
		Controller controller,
		const Settings::Builder::SearchEntry &entry) {
	if (!entry.deeplink.isEmpty()) {
		Core::App().openLocalUrl(
			entry.deeplink,
			QVariant::fromValue(ClickHandlerContext{
				.sessionWindow = base::make_weak(controller),
			}));
		return;
	} else if (!entry.id.isEmpty()) {
		controller->setHighlightControlId(entry.id);
	}
	controller->showSettings(entry.section);
}

void Fill(not_null<Ui::GenericBox*> box, Controller controller) {
	struct Content {
		std::vector<Action> actions;
		std::vector<SettingEntry> settings;
		bool settingsReady = false;
	};
	const auto content = box->lifetime().make_state<Content>();
	content->actions = CollectActions(controller);

	box->setNoContentMargin(true);
	box->setStyle(st::localAutomationBox);
	box->setWidth(CardWidth(box));
	box->setMinHeight(S(500));
	box->setMaxHeight(S(500));

	const auto bar = box->setPinnedToTopContent(
		object_ptr<Ui::RpWidget>(box));
	bar->resize(bar->width(), S(62));
	const auto field = Ui::CreateChild<Ui::InputField>(
		bar.get(),
		st::defaultMultiSelectSearchField,
		rpl::single(u"Go to a chat, a setting, or do something..."_q));
	const auto hint = u"Esc"_q;
	bar->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(bar);
		const auto side = S(22);
		st::menuIconSearch.paintInCenter(
			p,
			QRect(S(20), 0, side, bar->height()),
			st::windowActiveTextFg->c);
		const auto &font = st::normalFont;
		const auto w = font->width(hint) + S(16);
		const auto key = QRect(
			bar->width() - S(20) - w,
			(bar->height() - S(24)) / 2,
			w,
			S(24));
		{
			auto hq = PainterHighQualityEnabler(p);
			p.setPen(Qt::NoPen);
			p.setBrush(SoftAccent(0.1));
			p.drawRoundedRect(key, S(7), S(7));
		}
		p.setFont(font);
		p.setPen(st::windowSubTextFg);
		p.drawText(key, hint, style::al_center);
		p.fillRect(
			0,
			bar->height() - st::lineWidth,
			bar->width(),
			st::lineWidth,
			SoftAccent(0.12));
	}, bar->lifetime());
	bar->widthValue() | rpl::on_next([=](int width) {
		field->resizeToWidth(std::max(width - S(54) - S(80), S(60)));
		field->move(S(54), (bar->height() - field->height()) / 2);
	}, bar->lifetime());

	const auto list = box->addRow(
		object_ptr<List>(box, &controller->session()),
		style::margins(0, S(6), 0, S(6)));
	list->setEnsureVisible([=](int top, int bottom) {
		box->scrollToY(top, bottom + S(12));
	});

	const auto run = [=](Fn<void()> action) {
		return [=] {
			const auto weak = base::make_weak(controller);
			const auto copy = action;
			box->closeBox();
			// After this box, it would close the new one too.
			crl::on_main(weak, [=] { copy(); });
		};
	};
	const auto chatItem = [=](not_null<PeerData*> peer) {
		const auto history = peer->owner().historyLoaded(peer);
		const auto unread = history ? history->unreadCount() : 0;
		return ListItem{
			.peer = peer,
			.title = PeerTitle(peer),
			.text = AboutPeer(peer),
			.hover = u"Open"_q,
			.badge = unread
				? QLocale().toString(unread)
				: QString(),
			.click = run([=] { OpenPeer(controller, peer); }),
		};
	};
	const auto recent = [=] {
		auto result = ListGroup{ .title = u"Recent chats"_q };
		auto used = base::flat_set<not_null<PeerData*>>();
		const auto now = controller->activeChatCurrent().peer();
		const auto add = [&](not_null<PeerData*> peer) {
			if (peer != now
				&& int(result.items.size()) < kRecentShow
				&& !ChatLock::Hidden(peer)
				&& used.emplace(peer).second) {
				result.items.push_back(chatItem(peer));
			}
		};
		const auto i = States().find(controller.get());
		if (i != end(States())) {
			for (const auto &peer : i->second->recent) {
				add(peer);
			}
		}
		const auto chats = controller->session().data().chatsList();
		for (const auto &row : chats->indexed()->all()) {
			if (int(result.items.size()) >= kRecentShow) {
				break;
			} else if (const auto history = row->history()) {
				add(history->peer);
			}
		}
		return result;
	};
	const auto chats = [=](const QString &query, const QStringList &words) {
		auto result = ListGroup{ .title = u"Chats"_q };
		auto &owner = controller->session().data();
		auto found = std::vector<not_null<PeerData*>>();
		auto used = base::flat_set<not_null<PeerData*>>();
		const auto add = [&](not_null<PeerData*> peer) {
			// A locked chat should not be found by its name.
			if (!ChatLock::Hidden(peer) && used.emplace(peer).second) {
				found.push_back(peer);
			}
		};
		const auto prepared = TextUtilities::PrepareSearchWords(query);
		const auto addFrom = [&](not_null<Dialogs::IndexedList*> list) {
			for (const auto &row : list->filtered(prepared)) {
				if (const auto history = row->history()) {
					add(history->peer);
				}
			}
		};
		const auto self = controller->session().user();
		if (Fits(PeerTitle(self), words)) {
			add(self);
		}
		if (!prepared.isEmpty()) {
			addFrom(owner.chatsList()->indexed());
			if (const auto archive = owner.folderLoaded(Data::Folder::kId)) {
				addFrom(archive->chatsList()->indexed());
			}
			addFrom(owner.contactsNoChatsList());
		}
		ranges::stable_sort(found, ranges::greater(), [&](
				not_null<PeerData*> peer) {
			return PeerTitle(peer).startsWith(
				query,
				Qt::CaseInsensitive);
		});
		for (const auto &peer : found) {
			if (int(result.items.size()) >= kChatsShow) {
				break;
			}
			result.items.push_back(chatItem(peer));
		}
		return result;
	};
	const auto actions = [=](const QStringList &words) {
		auto result = ListGroup{ .title = u"Do something"_q };
		const auto add = [&](const Action &action) {
			if (int(result.items.size()) < kActionsShow) {
				result.items.push_back({
					.icon = action.icon,
					.title = action.title,
					.text = action.text,
					.hover = u"Enter"_q,
					.click = run(action.run),
				});
			}
		};
		if (words.isEmpty()) {
			for (const auto &action : content->actions) {
				if (action.first) {
					add(action);
				}
			}
			return result;
		}
		for (const auto &action : content->actions) {
			if (Fits(action.title, words)) {
				add(action);
			}
		}
		for (const auto &action : content->actions) {
			if (!Fits(action.title, words)
				&& Fits(action.title + ' ' + action.words, words)) {
				add(action);
			}
		}
		return result;
	};
	const auto settings = [=](const QStringList &words) {
		auto result = ListGroup{ .title = tr::lng_menu_settings(tr::now) };
		if (!content->settingsReady) {
			content->settingsReady = true;
			content->settings = CollectSettings(controller);
		}
		const auto add = [&](const SettingEntry &setting) {
			if (int(result.items.size()) < kSettingsShow) {
				const auto entry = setting.entry;
				result.items.push_back({
					.icon = entry.icon.icon
						? entry.icon.icon
						: &st::menuIconSettings,
					.title = entry.title,
					.text = setting.path.isEmpty()
						? tr::lng_menu_settings(tr::now)
						: setting.path,
					.hover = u"Open"_q,
					.click = run([=] { OpenSetting(controller, entry); }),
				});
			}
		};
		for (const auto &setting : content->settings) {
			if (Fits(setting.entry.title, words)) {
				add(setting);
			}
		}
		for (const auto &setting : content->settings) {
			if (!Fits(setting.entry.title, words)
				&& Fits(setting.entry.title + ' ' + setting.words, words)) {
				add(setting);
			}
		}
		return result;
	};
	const auto refresh = [=] {
		const auto query = field->getLastText().simplified();
		const auto words = Words(query);
		auto groups = std::vector<ListGroup>();
		if (words.isEmpty()) {
			groups.push_back(recent());
			groups.push_back(actions(words));
		} else {
			groups.push_back(chats(query, words));
			groups.push_back(actions(words));
			groups.push_back(settings(words));
			groups.push_back({
				.title = u"Messages"_q,
				.items = { ListItem{
					.icon = &st::menuIconSearch,
					.title = u"Search messages for \""_q + query + '"',
					.text = u"In all your chats"_q,
					.hover = u"Enter"_q,
					.click = run([=] {
						controller->searchMessages(query, {});
					}),
				} },
			});
		}
		list->setGroups(std::move(groups), words);
		box->scrollToY(0);
		list->choose(0);
	};
	field->changes() | rpl::on_next(refresh, field->lifetime());
	field->submits() | rpl::on_next([=] {
		list->activate();
	}, field->lifetime());
	field->cancelled() | rpl::on_next([=] {
		box->closeBox();
	}, field->lifetime());
	base::install_event_filter(field->rawTextEdit(), [=](
			not_null<QEvent*> e) {
		if (e->type() != QEvent::KeyPress) {
			return base::EventFilterResult::Continue;
		}
		const auto event = static_cast<QKeyEvent*>(e.get());
		const auto key = event->key();
		const auto delta = (key == Qt::Key_Down || key == Qt::Key_Tab)
			? 1
			: (key == Qt::Key_Up || key == Qt::Key_Backtab)
			? -1
			: (key == Qt::Key_PageDown)
			? kPage
			: (key == Qt::Key_PageUp)
			? -kPage
			: 0;
		if (!delta) {
			return base::EventFilterResult::Continue;
		}
		list->move(delta);
		return base::EventFilterResult::Cancel;
	});
	box->setFocusCallback([=] { field->setFocusFast(); });
	refresh();
}

} // namespace

void Attach(not_null<Window::SessionController*> controller) {
	const auto raw = controller.get();
	const auto state = States().emplace(
		raw,
		std::make_unique<State>()).first->second.get();
	controller->lifetime().add([=] { States().remove(raw); });

	controller->activeChatValue(
	) | rpl::on_next([=](Dialogs::Key key) {
		const auto peer = key.peer();
		if (!peer) {
			return;
		}
		auto &list = state->recent;
		list.erase(ranges::remove(list, not_null(peer)), end(list));
		list.insert(begin(list), peer);
		if (int(list.size()) > kRecentKeep) {
			list.pop_back();
		}
	}, controller->lifetime());

	Shortcuts::Requests(
	) | rpl::filter([=] {
		return (Core::App().activeWindow() == &controller->window())
			&& !controller->window().locked();
	}) | rpl::on_next([=](not_null<Shortcuts::Request*> request) {
		using Command = Shortcuts::Command;
		Features::Get().quickJump.current()
			&& request->check(Command::QuickJump)
			&& request->handle([=] {
			if (const auto box = state->box.get()) {
				box->closeBox();
			} else if (!controller->isLayerShown()) {
				Show(controller);
			}
			return true;
		});
	}, controller->lifetime());
}

void Show(not_null<Window::SessionController*> controller) {
	const auto i = States().find(controller.get());
	if (i == end(States())) {
		return;
	}
	auto box = Box(Fill, controller);
	i->second->box = base::make_weak(box.data());
	controller->show(std::move(box));
}

} // namespace Ayra::QuickJump
