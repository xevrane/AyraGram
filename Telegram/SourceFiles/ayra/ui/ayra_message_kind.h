// AyraGram: what a message is about, for catch up and saved messages.
#pragma once

#include "ayra/ui/ayra_list.h"

class HistoryItem;
class PeerData;

namespace Ayra {

enum class MessageKind {
	Photos,
	Links,
	Files,
	Voice,
	Notes,
	Music,
	Gifs,
	Other,
};

// Before the message is created, so that nothing extra is kept in memory.
[[nodiscard]] MessageKind KindOf(const MTPDmessage &data);
[[nodiscard]] MessageKind KindOf(not_null<HistoryItem*> item);

// The text without anything that is hidden under a spoiler.
[[nodiscard]] QString SafeText(const TextWithEntities &text);
[[nodiscard]] QString LinkOf(not_null<HistoryItem*> item);
[[nodiscard]] QString ForwardedFrom(not_null<HistoryItem*> item);
[[nodiscard]] QString ShortDate(TimeId date);

[[nodiscard]] ListItem MakeListItem(
	not_null<HistoryItem*> item,
	MessageKind kind);

// Creates the items the usual way, without adding them to the chat.
struct MessagesPage {
	int total = 0;
	std::vector<not_null<HistoryItem*>> items;
	MsgId last = 0; // The oldest one in the answer.
	int received = 0;
};
[[nodiscard]] const QVector<MTPMessage> *ApplyPeers(
	not_null<PeerData*> peer,
	const MTPmessages_Messages &result,
	int *total);
[[nodiscard]] MessagesPage ApplyPage(
	not_null<PeerData*> peer,
	const MTPmessages_Messages &result,
	Fn<bool(const MTPMessage&)> filter = nullptr);

} // namespace Ayra
