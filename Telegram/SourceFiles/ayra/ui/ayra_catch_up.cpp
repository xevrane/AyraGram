// AyraGram: what happened in a chat while you were away.
#include "ayra/ui/ayra_catch_up.h"

#include "ayra/ayra_features.h"
#include "ayra/ui/ayra_list.h"
#include "ayra/ui/ayra_message_kind.h"
#include "base/unixtime.h"
#include "data/data_changes.h"
#include "data/data_media_types.h"
#include "data/data_peer.h"
#include "data/data_poll.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_unread_things.h"
#include "main/main_session.h"
#include "menu/menu_mark_as_read.h"
#include "mtproto/sender.h"
#include "ui/effects/animations.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_widgets.h"

namespace Ayra::CatchUp {
namespace {

constexpr auto kEnough = 20; // Less than that is faster to just read.
constexpr auto kPerPage = 100;
constexpr auto kPages = 5;
constexpr auto kForYou = 6;
constexpr auto kLiked = 3;
constexpr auto kPolls = 3;
constexpr auto kPhotos = 4;
constexpr auto kLinks = 3;
constexpr auto kFiles = 3;
constexpr auto kSenders = 3;
constexpr auto kLikedMin = 2;

using Controller = not_null<Window::SessionController*>;

[[nodiscard]] int S(int value) {
	return style::ConvertScale(value);
}

struct Liked {
	FullMsgId id;
	int count = 0;
	QString text;
};

struct Mention {
	FullMsgId id;
	bool reply = false;
};

// Reads the missed messages once, keeps only the important ones.
class Loader final : public base::has_weak_ptr {
public:
	Loader(not_null<History*> history)
	: _history(history)
	, _api(&history->session().mtp())
	, _after(history->inboxReadTillId())
	, _unread(history->unreadCount()) {
		request();
	}

	[[nodiscard]] not_null<History*> history() const {
		return _history;
	}
	[[nodiscard]] int unread() const {
		return _unread;
	}
	[[nodiscard]] int seen() const {
		return _seen;
	}
	[[nodiscard]] bool finished() const {
		return _finished;
	}
	[[nodiscard]] bool failed() const {
		return _failed;
	}
	[[nodiscard]] bool partial() const {
		return _partial;
	}
	[[nodiscard]] TimeId since() const {
		return _since;
	}
	[[nodiscard]] MsgId first() const {
		return _first;
	}
	[[nodiscard]] rpl::producer<> updates() const {
		return _updates.events();
	}

	std::vector<Mention> mentions;
	std::vector<Liked> liked;
	std::vector<FullMsgId> polls;
	std::vector<FullMsgId> photos;
	std::vector<FullMsgId> links;
	std::vector<FullMsgId> files;
	std::vector<QString> senders;
	int photosCount = 0;
	int linksCount = 0;
	int filesCount = 0;

private:
	void request() {
		_api.request(MTPmessages_GetHistory(
			_history->peer->input(),
			MTP_int(_offset),
			MTP_int(0), // offset_date
			MTP_int(0), // add_offset
			MTP_int(kPerPage),
			MTP_int(0), // max_id
			MTP_int(_after),
			MTP_long(0) // hash
		)).done([=](const MTPmessages_Messages &result) {
			received(result);
		}).fail([=] {
			_finished = _failed = true;
			_updates.fire({});
		}).handleFloodErrors().send();
	}

	void received(const MTPmessages_Messages &result) {
		auto total = 0;
		const auto list = ApplyPeers(_history->peer, result, &total);
		const auto count = list ? int(list->size()) : 0;
		auto best = std::vector<std::pair<int, const MTPMessage*>>();
		if (list) {
			for (const auto &message : *list) {
				const auto id = IdFromMessage(message);
				if (!_offset || id < _offset) {
					_offset = id;
				}
				if (id <= _after) {
					continue;
				}
				message.match([&](const MTPDmessage &data) {
					if (!data.is_out()) {
						process(message, data, best);
					}
				}, [](const auto &) {
				});
			}
		}
		takeLiked(best);
		++_pages;
		_finished = (count < kPerPage / 2)
			|| (_seen >= _unread && _unread > 0)
			|| (_pages >= kPages);
		_partial = _finished && (_pages >= kPages) && (_seen < _unread);
		if (_finished) {
			finish();
		} else {
			request();
		}
		_updates.fire({});
	}

	void process(
			const MTPMessage &message,
			const MTPDmessage &data,
			std::vector<std::pair<int, const MTPMessage*>> &best) {
		++_seen;
		_since = data.vdate().v;
		_first = data.vid().v;
		if (const auto from = data.vfrom_id()) {
			++_writers[peerFromMTP(*from)];
		}
		const auto keep = [&](std::vector<FullMsgId> &list, int limit) {
			if (int(list.size()) < limit) {
				if (const auto id = create(message)) {
					list.push_back(id);
				}
			}
		};
		if (data.is_mentioned() && int(mentions.size()) < kForYou) {
			if (const auto id = create(message)) {
				mentions.push_back({ id, replied(data) });
			}
		}
		const auto media = data.vmedia();
		if (media && media->type() == mtpc_messageMediaPoll) {
			keep(polls, kPolls);
		}
		switch (KindOf(data)) {
		case MessageKind::Photos:
			++photosCount;
			keep(photos, kPhotos);
			break;
		case MessageKind::Links:
			++linksCount;
			keep(links, kLinks);
			break;
		case MessageKind::Files:
			++filesCount;
			keep(files, kFiles);
			break;
		default:
			break;
		}
		if (const auto reactions = data.vreactions()) {
			auto score = 0;
			for (const auto &one : reactions->data().vresults().v) {
				score += one.data().vcount().v;
			}
			if (score >= kLikedMin) {
				best.push_back({ score, &message });
			}
		}
	}

	// A mention of me has my name inside, otherwise it is a reply to me.
	[[nodiscard]] bool replied(const MTPDmessage &data) const {
		if (!data.vreply_to()) {
			return false;
		}
		const auto self = _history->session().user();
		const auto &text = data.vmessage().v;
		if (const auto entities = data.ventities()) {
			for (const auto &entity : entities->v) {
				const auto mine = entity.match([&](
						const MTPDmessageEntityMentionName &data) {
					return peerFromUser(data.vuser_id()) == self->id;
				}, [&](const MTPDmessageEntityMention &data) {
					const auto name = text.mid(
						data.voffset().v + 1,
						data.vlength().v - 1);
					return ranges::any_of(self->usernames(), [&](
							const QString &username) {
						return !username.compare(name, Qt::CaseInsensitive);
					});
				}, [](const auto &) {
					return false;
				});
				if (mine) {
					return false;
				}
			}
		}
		return true;
	}

	[[nodiscard]] FullMsgId create(const MTPMessage &message) {
		const auto item = _history->owner().addNewMessage(
			message,
			MessageFlags(),
			NewMessageType::Existing);
		return item ? item->fullId() : FullMsgId();
	}

	void takeLiked(std::vector<std::pair<int, const MTPMessage*>> &best) {
		ranges::stable_sort(
			best,
			ranges::greater(),
			&std::pair<int, const MTPMessage*>::first);
		for (const auto &[score, message] : best) {
			if (int(liked.size()) >= kLiked
				&& liked.back().count >= score) {
				break;
			}
			const auto id = create(*message);
			if (!id) {
				continue;
			}
			liked.push_back({ id, score, reactionsText(*message) });
			ranges::stable_sort(liked, ranges::greater(), &Liked::count);
			if (int(liked.size()) > kLiked) {
				liked.pop_back();
			}
		}
	}

	[[nodiscard]] QString reactionsText(const MTPMessage &message) const {
		auto list = std::vector<std::pair<int, QString>>();
		auto other = 0;
		const auto &data = message.c_message();
		for (const auto &one : data.vreactions()->data().vresults().v) {
			const auto count = one.data().vcount().v;
			one.data().vreaction().match([&](
					const MTPDreactionEmoji &emoji) {
				list.push_back({ count, qs(emoji.vemoticon()) });
			}, [&](const auto &) {
				other += count;
			});
		}
		ranges::stable_sort(
			list,
			ranges::greater(),
			&std::pair<int, QString>::first);
		auto result = QStringList();
		for (const auto &[count, emoji] : list) {
			if (int(result.size()) == 2) {
				break;
			}
			result.push_back(emoji + ' ' + QString::number(count));
		}
		return result.isEmpty()
			? CountText(other, u"reaction"_q)
			: result.join(u"  "_q);
	}

	void finish() {
		auto list = std::vector<std::pair<int, PeerId>>();
		for (const auto &[peerId, count] : _writers) {
			list.push_back({ count, peerId });
		}
		ranges::sort(list, ranges::greater());
		if (list.size() < 2) {
			return; // Only one person or a channel, everybody knows who.
		}
		for (const auto &[count, peerId] : list) {
			if (int(senders.size()) == kSenders) {
				break;
			}
			const auto peer = _history->owner().peer(peerId);
			senders.push_back(peer->shortName());
		}
	}

	const not_null<History*> _history;
	MTP::Sender _api;
	const MsgId _after = 0;
	const int _unread = 0;
	MsgId _offset = 0;
	MsgId _first = 0;
	TimeId _since = 0;
	int _pages = 0;
	int _seen = 0;
	bool _finished = false;
	bool _failed = false;
	bool _partial = false;
	base::flat_map<PeerId, int> _writers;
	rpl::event_stream<> _updates;

};

[[nodiscard]] QString SinceText(TimeId date) {
	const auto when = base::unixtime::parse(date);
	const auto days = when.date().daysTo(QDate::currentDate());
	const auto time = QLocale().toString(when.time(), QLocale::ShortFormat);
	return (days <= 0)
		? (u" since "_q + time)
		: (days == 1)
		? (u" since yesterday at "_q + time)
		: (u" since "_q + ShortDate(date));
}

[[nodiscard]] QString AboutText(not_null<const Loader*> loader) {
	auto result = CountText(
		std::max(loader->unread(), loader->seen()),
		u"new message"_q);
	if (!loader->finished()) {
		return result + u". Looking through them..."_q;
	} else if (loader->failed()) {
		return result;
	}
	if (loader->partial()) {
		result += u". Showing the newest "_q
			+ QLocale().toString(loader->seen());
	} else if (loader->since()) {
		result += SinceText(loader->since());
	}
	const auto &names = loader->senders;
	if (!names.empty()) {
		result += u". Most from "_q + names.front();
		for (auto i = 1; i != int(names.size()); ++i) {
			result += ((i + 1 == int(names.size())) ? u" and "_q : u", "_q)
				+ names[i];
		}
	}
	return result;
}

[[nodiscard]] std::vector<ListGroup> CollectGroups(
		not_null<const Loader*> loader,
		Fn<Fn<void()>(FullMsgId)> jump) {
	auto &owner = loader->history()->owner();
	auto result = std::vector<ListGroup>();
	const auto peerItem = [&](not_null<HistoryItem*> item) {
		return ListItem{
			.peer = item->from(),
			.title = PeerTitle(item->from()),
			.text = SafeText(item->inReplyText()),
			.right = ShortDate(item->date()),
			.hover = u"Show"_q,
			.id = item->fullId(),
			.click = jump(item->fullId()),
		};
	};
	auto mine = ListGroup{ .title = u"For you"_q };
	for (const auto &mention : loader->mentions) {
		if (const auto item = owner.message(mention.id)) {
			auto row = peerItem(item);
			row.title += mention.reply
				? u" replied to you"_q
				: u" mentioned you"_q;
			mine.items.push_back(std::move(row));
		}
	}
	result.push_back(std::move(mine));

	auto polls = ListGroup{ .title = u"Polls"_q };
	for (const auto &id : loader->polls) {
		const auto item = owner.message(id);
		const auto media = item ? item->media() : nullptr;
		if (const auto poll = media ? media->poll() : nullptr) {
			auto row = MakeListItem(item, MessageKind::Other);
			row.note = false;
			row.text = poll->voted()
				? u"You voted"_q
				: poll->closed()
				? u"Finished"_q
				: u"You did not vote yet"_q;
			row.hover = (poll->voted() || poll->closed())
				? u"Show"_q
				: u"Vote"_q;
			row.click = jump(id);
			polls.items.push_back(std::move(row));
		}
	}
	result.push_back(std::move(polls));

	auto liked = ListGroup{ .title = u"Most liked"_q };
	for (const auto &one : loader->liked) {
		if (const auto item = owner.message(one.id)) {
			auto row = peerItem(item);
			row.right = one.text;
			liked.items.push_back(std::move(row));
		}
	}
	result.push_back(std::move(liked));

	const auto shared = [&](
			const QString &title,
			const std::vector<FullMsgId> &ids,
			int count,
			MessageKind kind,
			bool tiles) {
		auto group = ListGroup{
			.title = title,
			.right = QLocale().toString(count),
			.tiles = tiles,
		};
		for (const auto &id : ids) {
			if (const auto item = owner.message(id)) {
				auto row = MakeListItem(item, kind);
				row.hover = u"Show"_q;
				row.click = jump(id);
				group.items.push_back(std::move(row));
			}
		}
		const auto more = count - int(group.items.size());
		if (tiles && more > 0 && !group.items.empty()) {
			group.items.back().badge = '+' + QString::number(more);
		}
		result.push_back(std::move(group));
	};
	shared(
		u"Photos and videos"_q,
		loader->photos,
		loader->photosCount,
		MessageKind::Photos,
		true);
	shared(
		u"Links"_q,
		loader->links,
		loader->linksCount,
		MessageKind::Links,
		false);
	shared(
		u"Files"_q,
		loader->files,
		loader->filesCount,
		MessageKind::Files,
		false);
	return result;
}

void Fill(
		not_null<Ui::GenericBox*> box,
		Controller controller,
		std::shared_ptr<Loader> loader,
		Fn<void()> read) {
	const auto history = loader->history();
	const auto peer = history->peer;

	box->setNoContentMargin(true);
	box->setStyle(st::localAutomationBox);
	box->setWidth(CardWidth(box));
	box->setMinHeight(S(300));
	box->setMaxHeight(S(600));

	// The list goes under this part, so the title is always visible.
	const auto top = box->setPinnedToTopContent(
		object_ptr<Ui::VerticalLayout>(box));
	top->add(
		object_ptr<Ui::FlatLabel>(
			top,
			u"Catch up on "_q + PeerTitle(peer),
			st::boxTitle),
		QMargins(S(24), S(20), S(64), S(2)));
	const auto about = top->add(
		object_ptr<Ui::FlatLabel>(
			top,
			AboutText(loader.get()),
			st::defaultSubTextLabel),
		QMargins(S(24), 0, S(24), S(12)));
	const auto close = Ui::CreateChild<Ui::IconButton>(
		top.get(),
		st::boxTitleClose);
	close->setClickedCallback([=] { box->closeBox(); });
	top->widthValue() | rpl::on_next([=](int width) {
		close->moveToRight(S(8), S(8), width);
	}, close->lifetime());

	const auto list = box->addRow(
		object_ptr<List>(box, &controller->session()),
		QMargins());

	const auto bar = box->setPinnedToBottomContent(
		object_ptr<Ui::RpWidget>(box));
	bar->resize(bar->width(), S(49));
	const auto start = Ui::CreateChild<TextPill>(
		bar.get(),
		u"Read from the start"_q,
		TextPill::Look::Soft);
	const auto done = Ui::CreateChild<TextPill>(
		bar.get(),
		u"Mark all as read"_q,
		TextPill::Look::Full);
	bar->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(bar);
		p.fillRect(0, 0, bar->width(), st::lineWidth, SoftAccent(0.12));
	}, bar->lifetime());
	bar->widthValue() | rpl::on_next([=](int width) {
		const auto y = S(14);
		done->move(width - S(16) - done->width(), y);
		start->move(done->x() - S(8) - start->width(), y);
	}, bar->lifetime());

	const auto leave = [=](Fn<void()> action) {
		const auto weak = base::make_weak(controller);
		box->closeBox();
		crl::on_main(weak, action);
	};
	const auto jump = [=](FullMsgId id) -> Fn<void()> {
		return [=] {
			leave([=] {
				if (const auto item = history->owner().message(id)) {
					controller->showMessage(item);
				}
			});
		};
	};
	start->setClickedCallback([=] {
		const auto first = (loader->finished() && !loader->partial())
			? loader->first()
			: MsgId();
		leave([=] {
			controller->showPeerHistory(
				history,
				Window::SectionShow::Way::ClearStack,
				first ? first : ShowAtUnreadMsgId);
		});
	});
	done->setClickedCallback([=] {
		leave([=] {
			MarkAsReadMenu::MarkAsReadThread(history);
			controller->showPeerHistory(
				history,
				Window::SectionShow::Way::ClearStack,
				ShowAtTheEndMsgId);
			if (read) {
				read();
			}
		});
	});
	const auto refresh = [=](bool appear) {
		about->setText(AboutText(loader.get()));
		if (loader->finished()) {
			list->setPlaceholder(loader->failed()
				? u"Could not read them"_q
				: u"Nothing special here"_q,
				loader->failed()
				? u"Check your internet and open this again."_q
				: u"No replies to you, no polls, no photos and no files."_q);
			list->setGroups(
				CollectGroups(loader.get(), jump),
				{},
				appear);
		} else {
			list->setPlaceholder(
				u"Looking through the messages..."_q,
				u"Nothing gets marked as read."_q);
		}
		top->resizeToWidth(box->width());
		list->resizeToWidth(box->width());
	};
	refresh(false);
	loader->updates() | rpl::on_next([=] {
		refresh(true);
	}, box->lifetime());
}

class Bar final : public ChatBar {
public:
	Bar(
		QWidget *parent,
		not_null<Window::SessionController*> controller,
		not_null<History*> history)
	: ChatBar(parent)
	, _controller(controller)
	, _history(history)
	, _count(history->unreadCount())
	, _show(this, u"Catch me up"_q, TextPill::Look::Full)
	, _close(this, st::boxTitleClose) {
		resize(width(), S(kHeight));
		_show.setClickedCallback([=] { open(); });
		_close.setClickedCallback([=] { collapse(); });
		_close.setAccessibleName(u"Close"_q);

		history->session().changes().historyUpdates(
			history,
			Data::HistoryUpdate::Flag::UnreadView
		) | rpl::on_next([=] {
			if (_opened) {
				return; // Can be opened again until the chat is closed.
			} else if (!_history->unreadCount()) {
				collapse();
			} else if (_history->unreadCount() > _count) {
				_count = _history->unreadCount();
				update();
			}
		}, lifetime());
	}

private:
	static constexpr auto kHeight = 52;

	void open() {
		_opened = true;
		if (!_loader || _loader->failed()) {
			_loader = std::make_shared<Loader>(_history);
		}
		_controller->show(Box(
			Fill,
			_controller,
			_loader,
			crl::guard(this, [=] { collapse(); })));
	}

	void collapse() {
		if (_collapsed) {
			return;
		}
		_collapsed = true;
		_closing.start([=](float64 value) {
			const auto now = int(base::SafeRound(S(kHeight) * value));
			resize(width(), now);
			if (!now) {
				hide();
			}
		}, 1., 0., st::slideWrapDuration, anim::easeOutCubic);
	}

	void resizeEvent(QResizeEvent *e) override {
		// The content leaves to the top together with the bottom edge.
		const auto shift = height() - S(kHeight);
		const auto top = [&](int inner) {
			return shift + (S(kHeight) - inner) / 2;
		};
		_close.moveToRight(S(6), top(_close.height()), width());
		_show.move(
			width() - S(6) - _close.width() - S(2) - _show.width(),
			top(_show.height()));
	}

	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		p.fillRect(rect(), st::topBarBg);
		const auto shift = height() - S(kHeight);
		p.fillRect(
			0,
			height() - st::lineWidth,
			width(),
			st::lineWidth,
			SoftAccent(0.12));
		const auto side = S(32);
		const auto icon = QRect(
			S(16),
			shift + (S(kHeight) - side) / 2,
			side,
			side);
		{
			auto hq = PainterHighQualityEnabler(p);
			p.setPen(Qt::NoPen);
			p.setBrush(SoftAccent(0.14));
			p.drawRoundedRect(icon, S(10), S(10));
		}
		st::menuIconReactions.paintInCenter(
			p,
			icon,
			st::windowActiveTextFg->c);
		const auto left = icon.x() + side + S(12);
		const auto available = _show.x() - S(10) - left;
		const auto &name = st::semiboldFont;
		const auto &text = st::normalFont;
		const auto top = shift
			+ (S(kHeight) - name->height - text->height) / 2;
		const auto mentions = _history->unreadMentions().count(0);
		p.setFont(name);
		p.setPen(st::windowFg);
		p.drawText(left, top + name->ascent, name->elided(
			CountText(_count, u"new message"_q),
			available));
		p.setFont(text);
		p.setPen(st::windowSubTextFg);
		p.drawText(left, top + name->height + text->ascent, text->elided(
			(mentions > 0)
				? ((mentions == 1)
					? u"1 is for you"_q
					: (QString::number(mentions) + u" are for you"_q))
				: u"See the important ones first"_q,
			available));
	}

	const not_null<Window::SessionController*> _controller;
	const not_null<History*> _history;
	int _count = 0;
	TextPill _show;
	Ui::IconButton _close;
	std::shared_ptr<Loader> _loader;
	Ui::Animations::Simple _closing;
	bool _opened = false;
	bool _collapsed = false;

};

} // namespace

bool Needed(not_null<History*> history) {
	return Features::Get().catchUp.current()
		&& !history->peer->isSelf()
		&& !history->isForum()
		&& (history->unreadCount() >= kEnough);
}

base::unique_qptr<ChatBar> MakeBar(
		not_null<QWidget*> bars,
		not_null<Window::SessionController*> controller,
		not_null<History*> history) {
	return base::make_unique_q<Bar>(bars.get(), controller, history);
}

void Show(
		not_null<Window::SessionController*> controller,
		not_null<History*> history) {
	controller->show(Box(
		Fill,
		controller,
		std::make_shared<Loader>(history),
		nullptr));
}

} // namespace Ayra::CatchUp
