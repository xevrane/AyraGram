// AyraGram: what a message is about, for catch up and saved messages.
#include "ayra/ui/ayra_message_kind.h"

#include "base/unixtime.h"
#include "data/data_channel.h"
#include "data/data_document.h"
#include "data/data_media_types.h"
#include "data/data_peer.h"
#include "data/data_photo.h"
#include "data/data_poll.h"
#include "data/data_session.h"
#include "data/data_web_page.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/text/format_values.h"
#include "styles/style_menu_icons.h"

#include <QtCore/QUrl>

namespace Ayra {
namespace {

constexpr auto kTextLimit = 240;

[[nodiscard]] QString ShortLink(const QString &link) {
	const auto url = QUrl(link.contains(u"://"_q)
		? link
		: (u"https://"_q + link));
	auto host = url.host();
	if (host.startsWith(u"www."_q)) {
		host = host.mid(4);
	}
	return host.isEmpty() ? link : host;
}

[[nodiscard]] QString WithoutScheme(const QString &text) {
	auto result = text;
	for (const auto &start : { u"https://"_q, u"http://"_q, u"www."_q }) {
		if (result.startsWith(start, Qt::CaseInsensitive)) {
			result = result.mid(start.size());
		}
	}
	while (result.endsWith('/')) {
		result.chop(1);
	}
	return result.isEmpty() ? text : result;
}

[[nodiscard]] QString Joined(const QString &first, const QString &from) {
	return from.isEmpty()
		? first
		: first.isEmpty()
		? (u"From "_q + from)
		: (first + u", from "_q + from);
}

} // namespace

MessageKind KindOf(const MTPDmessage &data) {
	const auto text = [&] {
		if (const auto entities = data.ventities()) {
			for (const auto &entity : entities->v) {
				if (entity.type() == mtpc_messageEntityUrl
					|| entity.type() == mtpc_messageEntityTextUrl) {
					return MessageKind::Links;
				}
			}
		}
		return data.vmessage().v.isEmpty()
			? MessageKind::Other
			: MessageKind::Notes;
	};
	const auto media = data.vmedia();
	if (!media) {
		return text();
	}
	return media->match([&](const MTPDmessageMediaEmpty &) {
		return text();
	}, [&](const MTPDmessageMediaWebPage &) {
		return MessageKind::Links;
	}, [&](const MTPDmessageMediaPhoto &) {
		return MessageKind::Photos;
	}, [&](const MTPDmessageMediaDocument &media) {
		if (media.is_voice() || media.is_round()) {
			return MessageKind::Voice;
		}
		const auto document = media.vdocument();
		if (!document || document->type() != mtpc_document) {
			return MessageKind::Other;
		}
		auto result = MessageKind::Files;
		for (const auto &one : document->c_document().vattributes().v) {
			switch (one.type()) {
			case mtpc_documentAttributeSticker:
			case mtpc_documentAttributeCustomEmoji:
				return MessageKind::Other;
			case mtpc_documentAttributeAnimated:
				return MessageKind::Gifs;
			case mtpc_documentAttributeVideo:
				result = MessageKind::Photos;
				break;
			case mtpc_documentAttributeAudio:
				result = MessageKind::Music;
				break;
			}
		}
		return result;
	}, [&](const auto &) {
		return MessageKind::Other;
	});
}

MessageKind KindOf(not_null<HistoryItem*> item) {
	if (item->isService()) {
		return MessageKind::Other;
	}
	const auto media = item->media();
	if (media && media->photo() && !media->webpage()) {
		return MessageKind::Photos;
	} else if (media && media->document() && !media->webpage()) {
		const auto document = media->document();
		return (document->isVoiceMessage() || document->isVideoMessage())
			? MessageKind::Voice
			: document->isSong()
			? MessageKind::Music
			: document->isGifv()
			? MessageKind::Gifs
			: document->isVideoFile()
			? MessageKind::Photos
			: document->sticker()
			? MessageKind::Other
			: MessageKind::Files;
	} else if (!LinkOf(item).isEmpty()) {
		return MessageKind::Links;
	} else if (media) {
		return MessageKind::Other;
	}
	return item->originalText().empty()
		? MessageKind::Other
		: MessageKind::Notes;
}

QString SafeText(const TextWithEntities &text) {
	auto result = text.text;
	for (const auto &entity : text.entities) {
		if (entity.type() == EntityType::Spoiler) {
			const auto till = std::min(
				entity.offset() + entity.length(),
				int(result.size()));
			for (auto i = std::max(entity.offset(), 0); i < till; ++i) {
				if (!result[i].isSpace()) {
					result[i] = QChar(0x2022);
				}
			}
		}
	}
	return result.left(kTextLimit).simplified();
}

QString LinkOf(not_null<HistoryItem*> item) {
	const auto media = item->media();
	const auto page = media ? media->webpage() : nullptr;
	if (page && !page->url.isEmpty()) {
		return page->url;
	}
	const auto &text = item->originalText();
	for (const auto &entity : text.entities) {
		if (entity.type() == EntityType::CustomUrl) {
			return entity.data();
		} else if (entity.type() == EntityType::Url) {
			return text.text.mid(entity.offset(), entity.length());
		}
	}
	return QString();
}

QString ForwardedFrom(not_null<HistoryItem*> item) {
	if (!item->Has<HistoryMessageForwarded>()) {
		return QString();
	} else if (const auto peer = item->originalSender()) {
		return peer->isSelf() ? QString() : PeerTitle(peer);
	} else if (const auto hidden = item->originalHiddenSenderInfo()) {
		return hidden->name;
	}
	return QString();
}

QString ShortDate(TimeId date) {
	const auto when = base::unixtime::parse(date);
	const auto days = when.date().daysTo(QDate::currentDate());
	return (days <= 0)
		? QLocale().toString(when.time(), QLocale::ShortFormat)
		: (days == 1)
		? u"Yesterday"_q
		: (days < 7)
		? langDayOfWeekFull(when.date())
		: langDayOfMonth(when.date());
}

ListItem MakeListItem(not_null<HistoryItem*> item, MessageKind kind) {
	auto result = ListItem();
	const auto media = item->media();
	const auto page = media ? media->webpage() : nullptr;
	const auto from = ForwardedFrom(item);
	const auto text = SafeText(item->originalText());
	result.id = item->fullId();
	result.origin = item->fullId();
	result.right = ShortDate(item->date());
	result.hover = u"Show in chat"_q;
	result.blurred = media && media->hasSpoiler();
	switch (kind) {
	case MessageKind::Photos:
	case MessageKind::Gifs: {
		result.icon = (kind == MessageKind::Gifs)
			? &st::menuIconGif
			: &st::menuIconPhoto;
		result.title = !text.isEmpty() ? text : u"Photo"_q;
		result.text = Joined(QString(), from);
		if (media) {
			result.photo = media->photo();
			result.document = result.photo ? nullptr : media->document();
			if (result.document) {
				result.badge = (kind == MessageKind::Gifs)
					? u"GIF"_q
					: Ui::FormatDurationText(
						result.document->duration() / 1000);
			}
		}
	} break;
	case MessageKind::Links: {
		const auto link = LinkOf(item);
		const auto host = ShortLink(link);
		const auto around = QString(text).remove(link).simplified();
		result.icon = &st::menuIconLink;
		result.title = (page && !page->title.isEmpty())
			? page->title.simplified()
			: !around.isEmpty()
			? around
			: WithoutScheme(link);
		result.title = WithoutScheme(result.title);
		result.text = Joined(host, from);
		if (page && page->photo && !result.blurred) {
			result.photo = page->photo;
		}
	} break;
	case MessageKind::Files:
	case MessageKind::Music: {
		const auto document = media ? media->document() : nullptr;
		const auto song = document ? document->song() : nullptr;
		result.icon = song ? &st::menuIconSoundSelect : &st::menuIconFile;
		result.title = (song && !song->title.isEmpty())
			? song->title.simplified()
			: (document && !document->filename().isEmpty())
			? document->filename()
			: u"File"_q;
		if (document) {
			result.text = Joined((song && !song->performer.isEmpty())
				? song->performer.simplified()
				: Ui::FormatSizeText(document->size), from);
			if (!song && document->hasThumbnail()) {
				result.document = document;
			}
		}
	} break;
	case MessageKind::Voice: {
		const auto document = media ? media->document() : nullptr;
		const auto round = document && document->isVideoMessage();
		result.icon = &st::menuIconSoundSelect;
		result.title = round ? u"Video message"_q : u"Voice message"_q;
		result.text = Joined(document
			? Ui::FormatDurationText(document->duration() / 1000)
			: QString(), from);
	} break;
	default: {
		const auto poll = media ? media->poll() : nullptr;
		result.icon = poll
			? &st::menuIconCreatePoll
			: &st::menuIconChatBubble;
		result.note = true;
		result.title = poll
			? SafeText(poll->question)
			: !text.isEmpty()
			? text
			: SafeText(item->inReplyText());
		result.text = Joined(QString(), from);
	} break;
	}
	return result;
}

const QVector<MTPMessage> *ApplyPeers(
		not_null<PeerData*> peer,
		const MTPmessages_Messages &result,
		int *total) {
	auto &owner = peer->owner();
	const auto apply = [&](const auto &data, int count) {
		owner.processUsers(data.vusers());
		owner.processChats(data.vchats());
		peer->processTopics(data.vtopics());
		if (total) {
			*total = count;
		}
		return &data.vmessages().v;
	};
	return result.match([&](const MTPDmessages_messages &data) {
		return apply(data, int(data.vmessages().v.size()));
	}, [&](const MTPDmessages_messagesSlice &data) {
		return apply(data, data.vcount().v);
	}, [&](const MTPDmessages_channelMessages &data) {
		if (const auto channel = peer->asChannel()) {
			channel->ptsReceived(data.vpts().v);
		}
		return apply(data, data.vcount().v);
	}, [&](const MTPDmessages_messagesNotModified &) {
		return (const QVector<MTPMessage>*)nullptr;
	});
}

MessagesPage ApplyPage(
		not_null<PeerData*> peer,
		const MTPmessages_Messages &result,
		Fn<bool(const MTPMessage&)> filter) {
	auto page = MessagesPage();
	const auto list = ApplyPeers(peer, result, &page.total);
	if (!list) {
		return page;
	}
	page.received = int(list->size());
	for (const auto &message : *list) {
		const auto id = IdFromMessage(message);
		if (!page.last || id < page.last) {
			page.last = id;
		}
		if (filter && !filter(message)) {
			continue;
		}
		const auto item = peer->owner().addNewMessage(
			message,
			MessageFlags(),
			NewMessageType::Existing);
		if (item) {
			page.items.push_back(item);
		}
	}
	return page;
}

} // namespace Ayra
