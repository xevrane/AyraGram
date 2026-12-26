// This file is part of AyraGram Desktop.
#include "ayra/ui/ayra_ghost.h"

#include "api/api_common.h"
#include "ayra/ayra_features.h"
#include "ayra/ayra_settings.h"
#include "ayra/ui/ayra_chat_lock.h"
#include "ayra/ui/ayra_list.h"
#include "ayra/utils/telegram_helpers.h"
#include "base/timer.h"
#include "base/unixtime.h"
#include "core/application.h"
#include "core/shortcuts.h"
#include "data/data_channel.h"
#include "data/data_chat.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "lang/lang_keys.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "settings.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/menu/menu_add_action_callback.h"
#include "ui/widgets/popup_menu.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"
#include "styles/style_ayra_icons.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_media_player.h"

#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSaveFile>

namespace Ayra::Ghost {
namespace {

constexpr auto kCheckEach = 5 * crl::time(1000);
constexpr auto kSaveDelay = 2 * crl::time(1000);
constexpr auto kUntoldFor = 30 * 86400;
constexpr auto kUntoldLimit = 200;
constexpr auto kSmallGroup = 100;
constexpr auto kAskAgainAfter = 30 * 60 * crl::time(1000);

using Id = std::pair<uint64, uint64>; // Account, chat.

struct Switches {
	bool read = true;
	bool stories = true;
	bool online = true;
	bool typing = true;
	bool offline = false;

	friend inline bool operator==(
		const Switches &,
		const Switches &) = default;
};

struct Automatic {
	TimeId till = 0;
	bool on = false; // Ghost mode was turned on by a timer.
	bool skip = false; // Turned off by the user, wait for the next time.
	Switches was;
};

struct Hidden {
	int64 till = 0;
	TimeId when = 0;
};

struct State {
	base::flat_map<Id, ChatRule> rules;
	base::flat_map<Id, Hidden> untold;
	base::flat_map<uint64, Automatic> automatic;
	base::flat_map<uint64, Switches> mixes;
	Daily daily;
	int onlyHere = 0;

	base::flat_map<Id, crl::time> approved;
	rpl::event_stream<> changes;
	std::unique_ptr<base::Timer> check;
	std::unique_ptr<base::Timer> save;
};

[[nodiscard]] QString Path() {
	return cWorkingDir() + u"tdata/ayra_ghost.json"_q;
}

[[nodiscard]] QString IdText(const Id &id) {
	return QString::number(id.first) + ':' + QString::number(id.second);
}

[[nodiscard]] std::optional<Id> ParseId(const QString &text) {
	const auto parts = text.split(u':');
	if (parts.size() != 2) {
		return {};
	}
	auto account = false;
	auto chat = false;
	const auto result = Id(
		parts[0].toULongLong(&account),
		parts[1].toULongLong(&chat));
	return (account && chat) ? result : std::optional<Id>();
}

[[nodiscard]] QJsonObject SwitchesJson(const Switches &value) {
	return {
		{ u"read"_q, value.read },
		{ u"stories"_q, value.stories },
		{ u"online"_q, value.online },
		{ u"typing"_q, value.typing },
		{ u"offline"_q, value.offline },
	};
}

[[nodiscard]] Switches ParseSwitches(const QJsonObject &data) {
	return {
		.read = data[u"read"_q].toBool(true),
		.stories = data[u"stories"_q].toBool(true),
		.online = data[u"online"_q].toBool(true),
		.typing = data[u"typing"_q].toBool(true),
		.offline = data[u"offline"_q].toBool(false),
	};
}

[[nodiscard]] QJsonObject RulesJson(const State &state) {
	auto rules = QJsonObject();
	for (const auto &[id, rule] : state.rules) {
		rules.insert(IdText(id), (rule == ChatRule::Always));
	}
	auto mixes = QJsonObject();
	for (const auto &[key, mix] : state.mixes) {
		mixes.insert(QString::number(key), SwitchesJson(mix));
	}
	return {
		{ u"chats"_q, rules },
		{ u"daily"_q, QJsonObject{
			{ u"enabled"_q, state.daily.enabled },
			{ u"from"_q, state.daily.from },
			{ u"till"_q, state.daily.till },
		} },
		{ u"mixes"_q, mixes },
	};
}

void FillRules(State &state, const QJsonObject &data) {
	state.rules.clear();
	const auto rules = data[u"chats"_q].toObject();
	for (auto i = rules.begin(); i != rules.end(); ++i) {
		if (const auto id = ParseId(i.key())) {
			state.rules.emplace(
				*id,
				i.value().toBool() ? ChatRule::Always : ChatRule::Never);
		}
	}
	state.mixes.clear();
	const auto mixes = data[u"mixes"_q].toObject();
	for (auto i = mixes.begin(); i != mixes.end(); ++i) {
		state.mixes.emplace(
			i.key().toULongLong(),
			ParseSwitches(i.value().toObject()));
	}
	const auto daily = data[u"daily"_q].toObject();
	const auto minutes = [&](const QString &name, int fallback) {
		return std::clamp(
			daily[name].toInt(fallback),
			0,
			Features::kDayMinutes - 1);
	};
	const auto usual = Daily();
	state.daily = {
		.enabled = daily[u"enabled"_q].toBool(),
		.from = minutes(u"from"_q, usual.from),
		.till = minutes(u"till"_q, usual.till),
	};
}

void Load(State &state) {
	auto file = QFile(Path());
	if (!file.open(QIODevice::ReadOnly)) {
		return;
	}
	const auto data = QJsonDocument::fromJson(file.readAll()).object();
	FillRules(state, data);
	const auto old = base::unixtime::now() - kUntoldFor;
	const auto untold = data[u"untold"_q].toObject();
	for (auto i = untold.begin(); i != untold.end(); ++i) {
		const auto entry = i.value().toObject();
		const auto when = TimeId(entry[u"when"_q].toDouble());
		if (const auto id = ParseId(i.key()); id && when > old) {
			state.untold.emplace(*id, Hidden{
				.till = int64(entry[u"till"_q].toDouble()),
				.when = when,
			});
		}
	}
	const auto automatic = data[u"automatic"_q].toObject();
	for (auto i = automatic.begin(); i != automatic.end(); ++i) {
		const auto entry = i.value().toObject();
		state.automatic.emplace(i.key().toULongLong(), Automatic{
			.till = TimeId(entry[u"till"_q].toDouble()),
			.on = entry[u"on"_q].toBool(),
			.skip = entry[u"skip"_q].toBool(),
			.was = ParseSwitches(entry[u"was"_q].toObject()),
		});
	}
}

void SaveNow(State &state) {
	if (state.save) {
		state.save->cancel();
	}
	auto data = RulesJson(state);
	auto untold = QJsonObject();
	for (const auto &[id, hidden] : state.untold) {
		untold.insert(IdText(id), QJsonObject{
			{ u"till"_q, double(hidden.till) },
			{ u"when"_q, double(hidden.when) },
		});
	}
	data.insert(u"untold"_q, untold);
	auto automatic = QJsonObject();
	for (const auto &[key, entry] : state.automatic) {
		automatic.insert(QString::number(key), QJsonObject{
			{ u"till"_q, double(entry.till) },
			{ u"on"_q, entry.on },
			{ u"skip"_q, entry.skip },
			{ u"was"_q, SwitchesJson(entry.was) },
		});
	}
	data.insert(u"automatic"_q, automatic);
	auto file = QSaveFile(Path());
	if (!file.open(QIODevice::WriteOnly)
		|| file.write(QJsonDocument(data).toJson()) < 0
		|| !file.commit()) {
		LOG(("Ghost Error: could not save the rules."));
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

void Changed() {
	auto &state = Get();
	SaveNow(state);
	state.changes.fire({});
}

[[nodiscard]] Id IdOf(not_null<const PeerData*> peer) {
	return { peer->session().userId().bare, peer->id.value };
}

[[nodiscard]] PeerData *PeerFor(
		not_null<Main::Session*> session,
		const Id &id) {
	return (id.first == session->userId().bare)
		? session->data().peerLoaded(PeerId(PeerIdHelper{ id.second }))
		: nullptr;
}

[[nodiscard]] Switches Current(uint64 key) {
	const auto &ghost = AyraSettings::ghost(key);
	return {
		.read = ghost.sendReadMessages(),
		.stories = ghost.sendReadStories(),
		.online = ghost.sendOnlinePackets(),
		.typing = ghost.sendUploadProgress(),
		.offline = ghost.sendOfflinePacketAfterOnline(),
	};
}

void Apply(uint64 key, const Switches &now) {
	auto &ghost = AyraSettings::ghost(key);
	if (!ghost.sendReadMessagesLocked()) {
		ghost.setSendReadMessages(now.read);
	}
	if (!ghost.sendReadStoriesLocked()) {
		ghost.setSendReadStories(now.stories);
	}
	if (!ghost.sendOnlinePacketsLocked()) {
		ghost.setSendOnlinePackets(now.online);
	}
	if (!ghost.sendUploadProgressLocked()) {
		ghost.setSendUploadProgress(now.typing);
	}
	if (!ghost.sendOfflinePacketAfterOnlineLocked()) {
		ghost.setSendOfflinePacketAfterOnline(now.offline);
	}
}

[[nodiscard]] Switches SwitchesFor(Mode mode) {
	switch (mode) {
	case Mode::Off: return Switches();
	case Mode::Quiet: return { .read = false, .typing = false };
	case Mode::Full: return {
		.read = false,
		.stories = false,
		.online = false,
		.typing = false,
		.offline = true,
	};
	case Mode::Custom: break;
	}
	Unexpected("Mode in Ghost::SwitchesFor.");
}

[[nodiscard]] std::vector<uint64> ActiveKeys() {
	if (AyraSettings::getInstance().useGlobalGhostMode()) {
		return { uint64() };
	}
	auto result = std::vector<uint64>();
	for (const auto &account : Core::App().domain().orderedAccounts()) {
		if (const auto session = account->maybeSession()) {
			result.push_back(session->userId().bare);
		}
	}
	return result;
}

void Check() {
	auto &state = Get();
	const auto now = base::unixtime::now();
	const auto inHours = state.daily.enabled
		&& Features::NowBetween(state.daily.from, state.daily.till);
	auto changed = false;
	for (const auto key : ActiveKeys()) {
		const auto i = state.automatic.find(key);
		if (i == end(state.automatic) && !inHours) {
			continue;
		}
		auto &entry = state.automatic[key];
		if (entry.on && CurrentMode(key) != Mode::Full) {
			// The user has changed something, so the timer is over.
			entry.on = false;
			entry.till = 0;
			entry.skip = inHours;
			changed = true;
		}
		if (entry.till && entry.till <= now) {
			entry.till = 0;
			changed = true;
		}
		if (entry.skip && !inHours) {
			entry.skip = false;
			changed = true;
		}
		const auto wanted = (entry.till > 0) || (inHours && !entry.skip);
		if (wanted && !entry.on) {
			entry.on = true;
			entry.was = Current(key);
			AyraSettings::ghost(key).setGhostModeEnabled(true);
			changed = true;
		} else if (!wanted && entry.on) {
			entry.on = false;
			Apply(key, entry.was);
			changed = true;
		}
	}
	if (changed) {
		Changed();
	}
}

[[nodiscard]] QString ShortName(not_null<PeerData*> peer) {
	return ChatLock::Hidden(peer)
		? ChatLock::HiddenName()
		: peer->shortName();
}

[[nodiscard]] QString WhenText(TimeId when) {
	const auto parsed = base::unixtime::parse(when);
	return (parsed.date() == QDate::currentDate())
		? QLocale().toString(parsed.time(), QLocale::ShortFormat)
		: QLocale().toString(parsed.date(), u"d MMM"_q);
}

// The chats that were not told, or the chats with their own rule.
void ChatsBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller,
		bool untold) {
	const auto session = &controller->session();
	box->setTitle(rpl::single(untold
		? u"Read but not told"_q
		: u"Chats with their own rule"_q));
	box->setWidth(CardWidth(box));
	box->addTopButton(st::boxTitleClose, [=] { box->closeBox(); });
	box->addRow(object_ptr<Ui::FlatLabel>(
		box,
		untold
			? u"You read these chats in ghost mode, so the other side does"
				" not know yet. Click a chat to send the read tick."_q
			: u"Click a chat to make it the same as all other chats. You can"
				" add a rule from the menu of any chat."_q,
		st::boxLabel));
	const auto list = box->addRow(
		object_ptr<List>(box, session),
		style::margins(0, st::boxRowPadding.left() / 2, 0, 0));
	list->setPlaceholder(
		untold ? u"Nothing here"_q : u"No rules yet"_q,
		untold
			? u"Everyone knows what you have read."_q
			: u"All chats follow your ghost mode."_q);
	const auto refresh = [=] {
		auto group = ListGroup();
		if (untold) {
			for (const auto &chat : UntoldChats(session)) {
				group.items.push_back({
					.peer = chat.peer,
					.title = PeerTitle(chat.peer),
					.text = u"Read without telling"_q,
					.right = WhenText(chat.when),
					.hover = u"Send read tick"_q,
					.click = [=] {
						// Changes this list, so not right from its click.
						crl::on_main(session, [=] { Tell(session, chat); });
					},
				});
			}
		} else {
			for (const auto &[peer, rule] : Rules(session)) {
				group.items.push_back({
					.peer = peer,
					.title = PeerTitle(peer),
					.text = (rule == ChatRule::Always)
						? u"Always hidden"_q
						: u"Never hidden"_q,
					.hover = u"Remove the rule"_q,
					.click = [=, peer = peer] {
						crl::on_main(session, [=] {
							SetRule(peer, ChatRule::Same);
						});
					},
				});
			}
		}
		auto groups = std::vector<ListGroup>();
		if (!group.items.empty()) {
			groups.push_back(std::move(group));
		}
		list->setGroups(std::move(groups));
	};
	refresh();
	Changes() | rpl::on_next(refresh, box->lifetime());

	if (untold && UntoldChats(session).size() > 1) {
		box->addButton(rpl::single(u"Send to all"_q), [=] {
			const auto chats = UntoldChats(session);
			box->closeBox();
			for (const auto &chat : chats) {
				Tell(session, chat);
			}
		});
	}
	box->addButton(tr::lng_close(), [=] { box->closeBox(); });
}

// Nobody can see who has read a message in a big group.
[[nodiscard]] bool TellsWhoRead(not_null<PeerData*> peer) {
	const auto channel = peer->asChannel();
	return Suits(peer)
		&& (!channel
			|| (channel->membersCount() > 0
				&& channel->membersCount() <= kSmallGroup));
}

void SetupShortcut(not_null<Window::SessionController*> controller) {
	Shortcuts::Requests(
	) | rpl::filter([=] {
		return (Core::App().activeWindow() == &controller->window())
			&& !controller->window().locked();
	}) | rpl::on_next([=](not_null<Shortcuts::Request*> request) {
		using Command = Shortcuts::Command;
		request->check(Command::ToggleGhost) && request->handle([=] {
			const auto key = KeyFor(&controller->session());
			const auto hide = (CurrentMode(key) != Mode::Full);
			SetMode(key, hide ? Mode::Full : Mode::Off);
			controller->showToast(hide
				? u"Ghost mode is on."_q
				: u"Ghost mode is off."_q);
			return true;
		});
	}, controller->lifetime());
}

} // namespace

void Attach(not_null<Window::SessionController*> controller) {
	auto &state = Get();
	if (!state.check) {
		state.check = std::make_unique<base::Timer>([] {
			if (Core::IsAppLaunched() && !Core::Quitting()) {
				Check();
			}
		});
		state.check->callEach(kCheckEach);
		state.save = std::make_unique<base::Timer>([] {
			SaveNow(Get());
		});
	}
	crl::on_main(controller, [] { Check(); });
	SetupShortcut(controller);
}

void AccountLoggedOut(uint64 selfId) {
	auto &state = Get();
	const auto clear = [&](auto &map) {
		for (auto i = begin(map); i != end(map);) {
			i = (i->first.first == selfId) ? map.erase(i) : (i + 1);
		}
	};
	clear(state.rules);
	clear(state.untold);
	clear(state.approved);
	state.automatic.remove(selfId);
	Changed();
}

ChatRule RuleFor(not_null<const PeerData*> peer) {
	const auto &rules = Get().rules;
	if (rules.empty()) {
		return ChatRule::Same;
	}
	const auto i = rules.find(IdOf(peer));
	return (i != end(rules)) ? i->second : ChatRule::Same;
}

void SetRule(not_null<const PeerData*> peer, ChatRule rule) {
	auto &rules = Get().rules;
	if (rule == ChatRule::Same) {
		rules.remove(IdOf(peer));
	} else {
		rules[IdOf(peer)] = rule;
	}
	Changed();
}

std::vector<std::pair<PeerData*, ChatRule>> Rules(
		not_null<Main::Session*> session) {
	auto result = std::vector<std::pair<PeerData*, ChatRule>>();
	for (const auto &[id, rule] : Get().rules) {
		if (const auto peer = PeerFor(session, id)) {
			result.push_back({ peer, rule });
		}
	}
	return result;
}

bool SendRead(not_null<const PeerData*> peer) {
	if (Get().onlyHere) {
		return false;
	}
	switch (RuleFor(peer)) {
	case ChatRule::Always: return false;
	case ChatRule::Never: return true;
	case ChatRule::Same: break;
	}
	return AyraSettings::ghost(&peer->session()).sendReadMessages();
}

bool SendTyping(not_null<const PeerData*> peer) {
	switch (RuleFor(peer)) {
	case ChatRule::Always: return false;
	case ChatRule::Never: return true;
	case ChatRule::Same: break;
	}
	return AyraSettings::ghost(&peer->session()).sendUploadProgress();
}

bool Suits(not_null<PeerData*> peer) {
	if (const auto user = peer->asUser()) {
		return !user->isSelf()
			&& !user->isBot()
			&& !user->isServiceUser()
			&& !user->isInaccessible();
	} else if (const auto channel = peer->asChannel()) {
		return channel->isMegagroup() && channel->amIn();
	}
	const auto chat = peer->asChat();
	return chat && chat->amIn();
}

bool HiddenIn(not_null<const PeerData*> peer) {
	return !SendRead(peer);
}

void Toggle(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer) {
	const auto hide = !HiddenIn(peer);
	const auto &ghost = AyraSettings::ghost(&peer->session());
	const auto usual = (ghost.sendReadMessages() != hide)
		&& (ghost.sendUploadProgress() != hide);
	SetRule(peer, usual
		? ChatRule::Same
		: hide
		? ChatRule::Always
		: ChatRule::Never);
	const auto name = ShortName(peer);
	controller->showToast(peer->isUser()
		? (hide
			? (name + u" will not see that you read or type."_q)
			: (name + u" can see when you read and type."_q))
		: (hide
			? u"This group will not see that you read or type."_q
			: u"This group can see when you read and type."_q));
}

void FillChatMenu(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer,
		const Ui::Menu::MenuCallback &addAction) {
	addAction(Ui::Menu::MenuCallback::Args{
		.text = u"Ghost Mode"_q,
		.handler = nullptr,
		.icon = &st::ayraGhostIcon,
		.fillSubmenu = [=](not_null<Ui::PopupMenu*> menu) {
			const auto now = RuleFor(peer);
			const auto add = [&](const QString &text, ChatRule rule) {
				menu->addAction(text, [=] {
					SetRule(peer, rule);
					controller->showToast((rule == ChatRule::Always)
						? u"Always hidden in this chat."_q
						: (rule == ChatRule::Never)
						? u"Never hidden in this chat."_q
						: u"This chat follows your ghost mode."_q);
				}, (now == rule) ? &st::mediaPlayerMenuCheck : nullptr);
			};
			add(u"Always hide me here"_q, ChatRule::Always);
			add(u"Never hide me here"_q, ChatRule::Never);
			add(u"Same as other chats"_q, ChatRule::Same);
		},
	});
}

rpl::producer<> Changes() {
	return Get().changes.events();
}

OnlyHere::OnlyHere() {
	++Get().onlyHere;
}

OnlyHere::~OnlyHere() {
	--Get().onlyHere;
}

uint64 KeyFor(not_null<Main::Session*> session) {
	return AyraSettings::getInstance().useGlobalGhostMode()
		? uint64()
		: session->userId().bare;
}

Mode CurrentMode(uint64 key) {
	const auto now = Current(key);
	const auto &ghost = AyraSettings::ghost(key);
	const auto matches = [&](Mode mode) {
		const auto full = SwitchesFor(mode);
		return (ghost.sendReadMessagesLocked() || now.read == full.read)
			&& (ghost.sendReadStoriesLocked()
				|| now.stories == full.stories)
			&& (ghost.sendOnlinePacketsLocked() || now.online == full.online)
			&& (ghost.sendUploadProgressLocked()
				|| now.typing == full.typing)
			&& (ghost.sendOfflinePacketAfterOnlineLocked()
				|| now.offline == full.offline);
	};
	const auto all = { Mode::Off, Mode::Quiet, Mode::Full };
	for (const auto mode : all) {
		if (now == SwitchesFor(mode)) {
			return mode;
		}
	}
	for (const auto mode : { Mode::Full, Mode::Quiet, Mode::Off }) {
		if (matches(mode)) {
			return mode;
		}
	}
	return Mode::Custom;
}

rpl::producer<Mode> ModeValue(uint64 key) {
	const auto &ghost = AyraSettings::ghost(key);
	return rpl::merge(
		ghost.sendReadMessagesValue() | rpl::to_empty,
		ghost.sendReadStoriesValue() | rpl::to_empty,
		ghost.sendOnlinePacketsValue() | rpl::to_empty,
		ghost.sendUploadProgressValue() | rpl::to_empty,
		ghost.sendOfflinePacketAfterOnlineValue() | rpl::to_empty,
		ghost.sendReadMessagesLockedValue() | rpl::to_empty,
		ghost.sendReadStoriesLockedValue() | rpl::to_empty,
		ghost.sendOnlinePacketsLockedValue() | rpl::to_empty,
		ghost.sendUploadProgressLockedValue() | rpl::to_empty,
		ghost.sendOfflinePacketAfterOnlineLockedValue() | rpl::to_empty
	) | rpl::map([=] {
		return CurrentMode(key);
	}) | rpl::distinct_until_changed();
}

void RememberMix(uint64 key) {
	if (CurrentMode(key) == Mode::Custom) {
		Get().mixes[key] = Current(key);
		SaveNow(Get());
	}
}

bool SetMode(uint64 key, Mode mode) {
	if (mode == Mode::Custom) {
		const auto &mixes = Get().mixes;
		const auto i = mixes.find(key);
		if (i == end(mixes)) {
			return false;
		}
		Apply(key, i->second);
	} else if (mode == Mode::Full) {
		AyraSettings::ghost(key).setGhostModeEnabled(true);
	} else {
		Apply(key, SwitchesFor(mode));
	}
	Get().approved.clear();
	Check();
	return true;
}

TimeId TimerTill(uint64 key) {
	const auto &map = Get().automatic;
	const auto i = map.find(key);
	return (i != end(map) && i->second.till > base::unixtime::now())
		? i->second.till
		: 0;
}

void StartTimer(uint64 key, TimeId till) {
	auto &entry = Get().automatic[key];
	if (!entry.on) {
		// The timer always turns it off in the end.
		const auto was = Current(key);
		entry.was = (CurrentMode(key) == Mode::Full) ? Switches() : was;
		entry.on = true;
		AyraSettings::ghost(key).setGhostModeEnabled(true);
	}
	entry.till = till;
	Changed();
	Check();
}

void StopTimer(uint64 key) {
	auto &map = Get().automatic;
	const auto i = map.find(key);
	if (i == end(map) || !i->second.till) {
		return;
	}
	i->second.till = 0;
	Changed();
	Check();
}

Daily DailyHours() {
	return Get().daily;
}

void SetDailyHours(Daily hours) {
	Get().daily = hours;
	Changed();
	Check();
}

void NoteHidden(not_null<History*> history, MsgId till) {
	const auto peer = history->peer;
	if (Get().onlyHere || !TellsWhoRead(peer) || !IsServerMsgId(till)) {
		return;
	}
	auto &state = Get();
	auto &entry = state.untold[IdOf(peer)];
	if (entry.till >= till.bare) {
		return;
	}
	entry = { .till = till.bare, .when = base::unixtime::now() };
	while (int(state.untold.size()) > kUntoldLimit) {
		state.untold.erase(ranges::min_element(
			state.untold,
			ranges::less(),
			[](const auto &pair) { return pair.second.when; }));
	}
	if (state.save) {
		state.save->callOnce(kSaveDelay);
	}
	state.changes.fire({});
}

void NoteTold(not_null<History*> history) {
	Forget(history->peer);
}

void NoteReadElsewhere(not_null<History*> history, MsgId till) {
	const auto &untold = Get().untold;
	const auto i = untold.find(IdOf(history->peer));
	if (i != end(untold) && i->second.till <= till.bare) {
		Forget(history->peer);
	}
}

std::vector<Untold> UntoldChats(not_null<Main::Session*> session) {
	auto result = std::vector<Untold>();
	for (const auto &[id, hidden] : Get().untold) {
		if (const auto peer = PeerFor(session, id)) {
			result.push_back({
				.peer = peer,
				.till = MsgId(hidden.till),
				.when = hidden.when,
			});
		}
	}
	ranges::sort(result, ranges::greater(), &Untold::when);
	return result;
}

rpl::producer<int> UntoldCount(not_null<Main::Session*> session) {
	return rpl::single(
		rpl::empty
	) | rpl::then(Changes()) | rpl::map([=] {
		return int(UntoldChats(session).size());
	}) | rpl::distinct_until_changed();
}

void ShowUntold(not_null<Window::SessionController*> controller) {
	controller->show(Box(ChatsBox, controller, true));
}

void ShowRules(not_null<Window::SessionController*> controller) {
	controller->show(Box(ChatsBox, controller, false));
}

void Tell(not_null<Main::Session*> session, const Untold &chat) {
	readHistory(session->data().history(chat.peer), chat.till);
}

void Forget(not_null<const PeerData*> peer) {
	auto &state = Get();
	if (state.untold.remove(IdOf(peer))) {
		if (state.save) {
			state.save->callOnce(kSaveDelay);
		}
		state.changes.fire({});
	}
}

bool WarnBeforeSend(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer,
		const Api::SendOptions &options,
		Fn<void()> send) {
	if (!send
		|| !Features::Get().ghostWarning.current()
		|| options.scheduled
		|| !Suits(peer)
		|| RuleFor(peer) == ChatRule::Never) {
		return false;
	}
	auto &state = Get();
	const auto &ghost = AyraSettings::ghost(&peer->session());
	if (ghost.isUseScheduledMessages()) {
		return false;
	}
	const auto id = IdOf(peer);
	const auto history = peer->owner().history(peer);
	const auto unread = state.untold.contains(id) || history->unreadCount();
	const auto read = unread
		&& !SendRead(peer)
		&& TellsWhoRead(peer)
		&& ghost.markReadAfterAction();
	const auto online = !ghost.sendOnlinePackets();
	if (!read && !online) {
		return false;
	}
	const auto i = state.approved.find(id);
	if (i != end(state.approved)
		&& crl::now() - i->second < kAskAgainAfter) {
		return false;
	}
	const auto who = peer->isUser() ? ShortName(peer) : u"the group"_q;
	const auto text = (read && online)
		? (who
			+ u" will see that you read the messages, and you can appear"_q
			+ u" online for a moment."_q)
		: read
		? (who + u" will see that you read the messages."_q)
		: u"you can appear online for a moment."_q;
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(u"You are in ghost mode"_q));
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			u"If you send this now, "_q + text,
			st::boxLabel));
		const auto silent = box->addRow(
			object_ptr<Ui::Checkbox>(
				box,
				u"Don't warn me again"_q,
				false,
				st::defaultBoxCheckbox),
			st::boxRowPadding + QMargins(0, st::boxRowPadding.left(), 0, 0));
		box->addButton(rpl::single(u"Send anyway"_q), [=] {
			if (silent->checked()) {
				Features::Set(Features::Get().ghostWarning, false);
			}
			Get().approved[id] = crl::now();
			const auto callback = send;
			box->closeBox();
			callback();
		});
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
	return true;
}

QJsonObject ToJson() {
	return RulesJson(Get());
}

void FromJson(const QJsonObject &data) {
	FillRules(Get(), data);
	Changed();
	Check();
}

} // namespace Ayra::Ghost
