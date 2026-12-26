// This file is part of AyraGram Desktop.
#pragma once

#include "data/data_msg_id.h"

class History;
class PeerData;

namespace Api {
struct SendOptions;
} // namespace Api

namespace Main {
class Session;
} // namespace Main

namespace Ui::Menu {
struct MenuCallback;
} // namespace Ui::Menu

namespace Window {
class SessionController;
} // namespace Window

namespace Ayra::Ghost {

enum class ChatRule : uchar {
	Same, // As in the settings of the account.
	Always,
	Never,
};

enum class Mode : uchar {
	Off,
	Quiet, // Hides reading and typing.
	Full,
	Custom,
};

void Attach(not_null<Window::SessionController*> controller);
void AccountLoggedOut(uint64 selfId);

// Single chats.
[[nodiscard]] ChatRule RuleFor(not_null<const PeerData*> peer);
void SetRule(not_null<const PeerData*> peer, ChatRule rule);
[[nodiscard]] std::vector<std::pair<PeerData*, ChatRule>> Rules(
	not_null<Main::Session*> session);

[[nodiscard]] bool SendRead(not_null<const PeerData*> peer);
[[nodiscard]] bool SendTyping(not_null<const PeerData*> peer);

// Chats where hiding makes sense: people and groups.
[[nodiscard]] bool Suits(not_null<PeerData*> peer);
[[nodiscard]] bool HiddenIn(not_null<const PeerData*> peer);
void Toggle(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer);
void FillChatMenu(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer,
	const Ui::Menu::MenuCallback &addAction);

// Rules, modes, timers or the list of chats have changed.
[[nodiscard]] rpl::producer<> Changes();

// While it exists, nothing at all is sent about the reading.
class OnlyHere final {
public:
	OnlyHere();
	~OnlyHere();
};

// Modes. The id is a user id, or 0 for the settings of all accounts.
[[nodiscard]] uint64 KeyFor(not_null<Main::Session*> session);
[[nodiscard]] Mode CurrentMode(uint64 key);
[[nodiscard]] rpl::producer<Mode> ModeValue(uint64 key);

// Returns false if there is no custom mix to bring back.
bool SetMode(uint64 key, Mode mode);
void RememberMix(uint64 key);

// Timers.
[[nodiscard]] TimeId TimerTill(uint64 key);
void StartTimer(uint64 key, TimeId till);
void StopTimer(uint64 key);
struct Daily {
	bool enabled = false;
	int from = 9 * 60; // Minutes from midnight.
	int till = 18 * 60;
};
[[nodiscard]] Daily DailyHours();
void SetDailyHours(Daily hours);

// Chats that were read here, but the other side was not told.
struct Untold {
	PeerData *peer = nullptr;
	MsgId till = 0;
	TimeId when = 0;
};
void NoteHidden(not_null<History*> history, MsgId till);
void NoteTold(not_null<History*> history);
void NoteReadElsewhere(not_null<History*> history, MsgId till);
[[nodiscard]] std::vector<Untold> UntoldChats(
	not_null<Main::Session*> session);
[[nodiscard]] rpl::producer<int> UntoldCount(
	not_null<Main::Session*> session);
void ShowUntold(not_null<Window::SessionController*> controller);
void ShowRules(not_null<Window::SessionController*> controller);
void Tell(not_null<Main::Session*> session, const Untold &chat);
void Forget(not_null<const PeerData*> peer);

// Shows the box and returns true, if sending would give the user away.
[[nodiscard]] bool WarnBeforeSend(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer,
	const Api::SendOptions &options,
	Fn<void()> send);

// For the backup. The timers and the read chats are not a part of it.
[[nodiscard]] QJsonObject ToJson();
void FromJson(const QJsonObject &data);

} // namespace Ayra::Ghost
