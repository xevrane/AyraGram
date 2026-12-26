// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "ayra/data/messages_storage.h"

#include "ayra/data/ayra_database.h"
#include "ayra/utils/ayra_mapper.h"
#include "ayra/utils/telegram_helpers.h"
#include "base/unixtime.h"
#include "data/data_forum_topic.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "main/main_session.h"

namespace AyraMessages {
namespace {

template <typename DerivedMessage>
[[nodiscard]] std::vector<AyraMessageBase> ConvertToBase(
		const std::vector<DerivedMessage> &messages) {
	auto based = std::vector<AyraMessageBase>();
	based.reserve(messages.size());
	for (const auto &msg : messages) {
		based.push_back(static_cast<AyraMessageBase>(msg));
	}
	return based;
}

[[nodiscard]] ID SessionUserId(not_null<Main::Session*> session) {
	return ID(session->userId().bare & PeerId::kChatTypeMask);
}

void Map(not_null<HistoryItem*> item, AyraMessageBase &message) {
	const auto userId = SessionUserId(&item->history()->session());

	message.userId = userId;
	message.dialogId = getDialogIdFromPeer(item->history()->peer);
	message.groupedId = item->groupId().raw();
	message.peerId = item->history()->peer->id.value & PeerId::kChatTypeMask;
	message.fromId = item->from()->id.value & PeerId::kChatTypeMask;
	if (item->topic()) {
		message.topicId = item->topicRootId().bare;
	} else {
		message.topicId = 0;
	}
	message.messageId = item->id.bare;
	message.date = item->date();
	message.flags = AyraMapper::mapItemFlagsToMTPFlags(item);

	if (const auto edited = item->Get<HistoryMessageEdited>()) {
		message.editDate = edited->date;
	} else {
		message.editDate = base::unixtime::now();
	}

	message.views = item->viewsCount();
	message.fwdFlags = 0;
	message.fwdFromId = 0;
	// message.fwdName
	message.fwdDate = 0;
	// message.fwdPostAuthor
	if (const auto msgsigned = item->Get<HistoryMessageSigned>()) {
		message.postAuthor = msgsigned->author.toStdString();
	}
	message.replyFlags = 0;
	message.replyMessageId = 0;
	message.replyPeerId = 0;
	message.replyTopId = 0;
	message.replyForumTopic = false;
	// message.replySerialized
	// message.replyMarkupSerialized
	message.entityCreateDate = base::unixtime::now();

	auto serializedText = AyraMapper::serializeTextWithEntities(item);
	message.text = std::move(serializedText.first);
	message.textEntities = std::move(serializedText.second);

	// todo: implement mapping
	message.mediaPath = "/";
	// message.hqThumbPath
	message.documentType = 0; // document type none
	// message.documentSerialized
	// message.thumbsSerialized
	// message.documentAttributesSerialized
	// message.mimeType
}

} // namespace

void addEditedMessage(not_null<HistoryItem*> item) {
	auto message = EditedMessage();
	Map(item, message);

	if (message.text.empty()) {
		return;
	}

	AyraDatabase::addEditedMessage(message);
}

std::vector<AyraMessageBase> getEditedMessages(
		not_null<HistoryItem*> item,
		ID minId,
		ID maxId,
		int totalLimit) {
	const auto userId = SessionUserId(&item->history()->session());
	const auto dialogId = getDialogIdFromPeer(item->history()->peer);
	const auto msgId = item->id.bare;

	return ConvertToBase(AyraDatabase::getEditedMessages(
		userId,
		dialogId,
		msgId,
		minId,
		maxId,
		totalLimit));
}

bool hasRevisions(not_null<HistoryItem*> item) {
	const auto userId = SessionUserId(&item->history()->session());
	const auto dialogId = getDialogIdFromPeer(item->history()->peer);
	const auto msgId = item->id.bare;

	return AyraDatabase::hasRevisions(userId, dialogId, msgId);
}

void removeEditedMessage(ID fakeId) {
	AyraDatabase::removeEditedMessage(fakeId);
}

void addDeletedMessage(not_null<HistoryItem*> item) {
	auto message = DeletedMessage();
	Map(item, message);

	if (message.text.empty()) {
		return;
	}

	AyraDatabase::addDeletedMessage(message);
}

std::vector<AyraMessageBase> getDeletedMessages(
		not_null<PeerData*> peer,
		ID topicId,
		ID minId,
		ID maxId,
		int totalLimit,
		const QString &searchQuery) {
	const auto userId = SessionUserId(&peer->session());
	return ConvertToBase(AyraDatabase::getDeletedMessages(
		userId,
		getDialogIdFromPeer(peer),
		topicId,
		minId,
		maxId,
		totalLimit,
		searchQuery.toStdString()));
}

bool hasDeletedMessages(not_null<PeerData*> peer, ID topicId) {
	const auto userId = SessionUserId(&peer->session());
	return AyraDatabase::hasDeletedMessages(userId, getDialogIdFromPeer(peer), topicId);
}

void removeDeletedMessage(not_null<HistoryItem*> item) {
	removeDeletedMessage(item->history()->peer, item->id.bare);
}

void removeDeletedMessage(not_null<PeerData*> peer, ID messageId) {
	const auto userId = SessionUserId(&peer->session());
	AyraDatabase::removeDeletedMessage(userId, getDialogIdFromPeer(peer), messageId);
}

void clearDeletedMessages(not_null<PeerData*> peer, ID topicId) {
	const auto userId = SessionUserId(&peer->session());
	AyraDatabase::clearDeletedMessages(userId, getDialogIdFromPeer(peer), topicId);
}

} // namespace AyraMessages
