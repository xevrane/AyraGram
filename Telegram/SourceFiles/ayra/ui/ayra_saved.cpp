// AyraGram: saved messages sorted by what they are.
#include "ayra/ui/ayra_saved.h"

#include "ayra/ui/ayra_catch_up.h"
#include "ayra/ui/ayra_list.h"
#include "base/timer.h"
#include "base/unixtime.h"
#include "core/click_handler_types.h"
#include "data/data_changes.h"
#include "data/data_media_types.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "mainwindow.h"
#include "mtproto/sender.h"
#include "ui/basic_click_handlers.h"
#include "ui/effects/animations.h"
#include "ui/painter.h"
#include "ui/text/text_utilities.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/popup_menu.h"
#include "ui/widgets/scroll_area.h"
#include "window/window_session_controller.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_widgets.h"

#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>

namespace Ayra::Saved {
namespace {

constexpr auto kPerPage = 100;
constexpr auto kSearchDelay = crl::time(250);
constexpr auto kNotesAtOnce = 3; // Pages to count the notes on opening.
constexpr auto kSwitch = crl::time(200);

constexpr auto kChat = -1;
constexpr auto kKinds = std::array{
	MessageKind::Photos,
	MessageKind::Links,
	MessageKind::Files,
	MessageKind::Voice,
	MessageKind::Notes,
	MessageKind::Music,
	MessageKind::Gifs,
};
constexpr auto kCount = int(kKinds.size());
constexpr auto kNotes = 4;
constexpr auto kUsual = 5; // The other ones are shown if not empty.

struct OpenRequest {
	not_null<Window::SessionController*> controller;
	int tab = kChat;
};

[[nodiscard]] rpl::event_stream<OpenRequest> &OpenRequests() {
	static auto result = rpl::event_stream<OpenRequest>();
	return result;
}

[[nodiscard]] int S(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] QString NameOf(int tab) {
	switch (tab) {
	case kChat: return u"Chat"_q;
	case 0: return u"Photos"_q;
	case 1: return u"Links"_q;
	case 2: return u"Files"_q;
	case 3: return u"Voice"_q;
	case 4: return u"Notes"_q;
	case 5: return u"Music"_q;
	case 6: return u"GIFs"_q;
	}
	Unexpected("Tab in Saved::NameOf.");
}

[[nodiscard]] MTPMessagesFilter FilterOf(int tab) {
	switch (tab) {
	case 0: return MTP_inputMessagesFilterPhotoVideo();
	case 1: return MTP_inputMessagesFilterUrl();
	case 2: return MTP_inputMessagesFilterDocument();
	case 3: return MTP_inputMessagesFilterRoundVoice();
	case 5: return MTP_inputMessagesFilterMusic();
	case 6: return MTP_inputMessagesFilterGif();
	}
	return MTP_inputMessagesFilterEmpty();
}

[[nodiscard]] QString GroupOf(TimeId date) {
	const auto when = base::unixtime::parse(date).date();
	const auto today = QDate::currentDate();
	const auto days = when.daysTo(today);
	return (days <= 0)
		? u"Today"_q
		: (days < 7)
		? u"This week"_q
		: (when.year() == today.year())
		? langMonthFull(when)
		: langMonthOfYearFull(when.month(), when.year());
}

// All messages of one kind, the newest one is first.
struct Feed {
	std::vector<not_null<HistoryItem*>> items;
	MsgId offset = 0;
	int total = -1;
	int pages = 0;
	bool started = false;
	bool loading = false;
	bool finished = false;
	bool failed = false;
};

class Bar final : public ChatBar {
public:
	Bar(
		QWidget *parent,
		not_null<QWidget*> pageParent,
		not_null<Window::SessionController*> controller,
		not_null<History*> history,
		Fn<void()> restack,
		Fn<void()> focus);

	void setAreas(QRect header, QRect messages) override;
	void restore() override;
	void raisePage() override;
	void raiseSearch() override;
	void showChat() override;
	bool showSearch() override;
	bool escape() override;

private:
	static constexpr auto kHeight = 46;

	struct Tab {
		int id = kChat;
		QRect rect;
		QString name;
		QString count;
	};
	struct Return {
		int tab = kChat;
		QString query;
		int top = 0;
	};

	void requestCounts();
	void load(int tab);
	void loadSearch();
	void add(int tab, MessagesPage &&page);
	void itemAdded(not_null<HistoryItem*> item);
	void itemRemoved(not_null<const HistoryItem*> item);

	void switchTab(int tab);
	void switchTo(int tab, bool keepReturn = false);
	void jump(FullMsgId id);
	void goBack();
	void hideSearch();
	void searchChanged();
	void refresh(bool appear = false);
	void refreshLater();
	[[nodiscard]] bool organized() const;
	[[nodiscard]] bool foundLocally(not_null<HistoryItem*> item) const;
	[[nodiscard]] std::vector<not_null<HistoryItem*>> found() const;
	[[nodiscard]] QString countText(
		int tab,
		const std::vector<not_null<HistoryItem*>> &found) const;
	[[nodiscard]] ListItem row(not_null<HistoryItem*> item, int tab);
	void showMenu(FullMsgId id, QPoint position);

	void setupPage(not_null<QWidget*> parent);
	void setupHeader(not_null<QWidget*> parent);
	void updateTabs();
	void layoutTabs();
	void ensureTabVisible();
	void setShift(int shift);
	[[nodiscard]] const Tab *tabAt(QPoint position) const;
	[[nodiscard]] QRectF activeRect() const;

	void resizeEvent(QResizeEvent *e) override;
	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void wheelEvent(QWheelEvent *e) override;
	void leaveEventHook(QEvent *e) override;

	const not_null<Window::SessionController*> _controller;
	const not_null<History*> _history;
	const Fn<void()> _restack;
	const Fn<void()> _focus;
	MTP::Sender _api;
	MTP::Sender _searchApi;
	mtpRequestId _searchRequest = 0;

	std::array<Feed, kCount> _feeds;
	int _tab = kChat;
	QString _query;
	QStringList _words;
	Feed _search;
	std::optional<Return> _return;

	std::vector<Tab> _tabs;
	int _tabsWidth = 0;
	int _shift = 0;
	QRectF _activeFrom;
	Ui::Animations::Simple _activeMove;
	Ui::HoverGlide _glide;
	TextPill _back;

	base::unique_qptr<Ui::RpWidget> _page;
	Ui::ScrollArea *_scroll = nullptr;
	List *_list = nullptr;
	base::unique_qptr<Ui::RpWidget> _header;
	Ui::InputField *_field = nullptr;
	bool _searching = false;
	int _tabBeforeSearch = kChat;

	base::unique_qptr<Ui::PopupMenu> _menu;
	base::Timer _searchTimer;
	base::Timer _refreshTimer;

};

Bar::Bar(
	QWidget *parent,
	not_null<QWidget*> pageParent,
	not_null<Window::SessionController*> controller,
	not_null<History*> history,
	Fn<void()> restack,
	Fn<void()> focus)
: ChatBar(parent)
, _controller(controller)
, _history(history)
, _restack(std::move(restack))
, _focus(std::move(focus))
, _api(&history->session().mtp())
, _searchApi(&history->session().mtp())
, _glide([=](QRect rect) { update(rect); })
, _back(this, u"Back"_q, TextPill::Look::Soft)
, _searchTimer([=] { loadSearch(); })
, _refreshTimer([=] { refresh(); }) {
	setMouseTracking(true);
	resize(width(), S(kHeight));
	_back.hide();
	_back.setClickedCallback([=] { goBack(); });

	setupPage(pageParent);
	setupHeader(pageParent);
	updateTabs();
	requestCounts();
	load(kNotes);

	const auto session = &history->session();
	session->data().newItemAdded(
	) | rpl::filter([=](not_null<HistoryItem*> item) {
		return (item->history() == history);
	}) | rpl::on_next([=](not_null<HistoryItem*> item) {
		itemAdded(item);
	}, lifetime());
	session->data().itemRemoved(
	) | rpl::filter([=](not_null<const HistoryItem*> item) {
		return (item->history() == history);
	}) | rpl::on_next([=](not_null<const HistoryItem*> item) {
		itemRemoved(item);
	}, lifetime());
	session->changes().messageUpdates(
		Data::MessageUpdate::Flag::Edited
	) | rpl::filter([=](const Data::MessageUpdate &update) {
		return (update.item->history() == history);
	}) | rpl::on_next([=] {
		refreshLater();
	}, lifetime());

	OpenRequests().events(
	) | rpl::filter([=](const OpenRequest &request) {
		return (request.controller == controller);
	}) | rpl::on_next([=](const OpenRequest &request) {
		hideSearch();
		switchTo(request.tab);
	}, lifetime());
}

void Bar::setupPage(not_null<QWidget*> parent) {
	_page = base::make_unique_q<Ui::RpWidget>(parent.get());
	const auto page = _page.get();
	page->hide();
	page->paintRequest() | rpl::on_next([=](QRect clip) {
		QPainter(page).fillRect(clip, st::windowBg);
	}, page->lifetime());
	_scroll = Ui::CreateChild<Ui::ScrollArea>(page, st::boxScroll);
	_list = _scroll->setOwnedWidget(
		object_ptr<List>(_scroll, &_history->session())).data();
	_list->setNearEnd([=] {
		if (!organized() || !_query.isEmpty()) {
			return;
		} else if (_feeds[_tab].started && !_feeds[_tab].failed) {
			load(_tab);
		}
	});
	_list->setMenu([=](FullMsgId id, QPoint position) {
		showMenu(id, position);
	});
	page->sizeValue() | rpl::on_next([=](QSize size) {
		if (size.isEmpty()) {
			return;
		}
		_scroll->setGeometry(QRect(QPoint(), size));
		// Too long rows are hard to follow with the eyes.
		_list->setSidePadding(
			std::max((size.width() - S(780)) / 2, S(14)));
		_list->resizeToWidth(size.width());
	}, page->lifetime());
}

void Bar::setupHeader(not_null<QWidget*> parent) {
	_header = base::make_unique_q<Ui::RpWidget>(parent.get());
	const auto header = _header.get();
	header->hide();
	_field = Ui::CreateChild<Ui::InputField>(
		header,
		st::defaultMultiSelectSearchField,
		rpl::single(u"Search everything you saved"_q));
	const auto close = Ui::CreateChild<Ui::IconButton>(
		header,
		st::boxTitleClose);
	close->setClickedCallback([=] { hideSearch(); });
	close->setAccessibleName(u"Close search"_q);
	header->paintRequest() | rpl::on_next([=](QRect clip) {
		auto p = QPainter(header);
		p.fillRect(clip, st::topBarBg);
		st::menuIconSearch.paintInCenter(
			p,
			QRect(S(20), 0, S(24), header->height()),
			st::windowActiveTextFg->c);
	}, header->lifetime());
	header->sizeValue() | rpl::on_next([=](QSize size) {
		close->moveToRight(
			S(8),
			(size.height() - close->height()) / 2,
			size.width());
		const auto left = S(56);
		_field->resizeToWidth(std::max(close->x() - S(8) - left, S(60)));
		_field->move(left, (size.height() - _field->height()) / 2);
	}, header->lifetime());
	_field->changes() | rpl::on_next([=] {
		searchChanged();
	}, _field->lifetime());
	_field->cancelled() | rpl::on_next([=] {
		hideSearch();
	}, _field->lifetime());
}

void Bar::setAreas(QRect header, QRect messages) {
	_header->setGeometry(header);
	const auto together = (parentWidget() == _page->parentWidget());
	const auto top = together ? (y() + height()) : messages.y();
	_page->setGeometry(
		messages.x(),
		top,
		messages.width(),
		std::max(messages.bottom() + 1 - top, 0));
}

void Bar::restore() {
	const auto shown = organized();
	if (_page->isHidden() == shown) {
		_page->setVisible(shown);
		if (shown) {
			_restack();
		}
	}
	if (_header->isHidden() == _searching) {
		_header->setVisible(_searching);
		if (_searching) {
			_header->raise();
		}
	}
}

void Bar::raisePage() {
	_page->raise();
}

void Bar::raiseSearch() {
	_header->raise();
}

bool Bar::organized() const {
	return (_tab != kChat) || !_query.isEmpty();
}

void Bar::showChat() {
	if (organized() || _searching) {
		_return = std::nullopt;
		hideSearch();
		switchTo(kChat);
	}
}

bool Bar::showSearch() {
	_return = std::nullopt;
	_searching = true;
	restore();
	_field->setFocusFast();
	refresh();
	return true;
}

void Bar::hideSearch() {
	if (!_searching) {
		return;
	}
	_searching = false;
	_searchTimer.cancel();
	_searchApi.request(base::take(_searchRequest)).cancel();
	_search = Feed();
	if (!_query.isEmpty()) {
		switchTab(_tabBeforeSearch);
	}
	_field->setText(QString());
	_query = QString();
	_words.clear();
	restore();
	refresh(true);
	_focus();
}

bool Bar::escape() {
	if (_searching) {
		hideSearch();
		return true;
	} else if (_tab != kChat) {
		switchTo(kChat);
		return true;
	}
	return false;
}

void Bar::searchChanged() {
	const auto query = _field->getLastText().simplified();
	if (!_searching || _query == query) {
		return;
	}
	if (_query.isEmpty()) {
		// Look in everything first, a tab can be pressed after that.
		_tabBeforeSearch = _tab;
		switchTab(kChat);
	} else if (query.isEmpty()) {
		switchTab(_tabBeforeSearch);
	}
	_query = query;
	_words = query.split(' ', Qt::SkipEmptyParts);
	_searchApi.request(base::take(_searchRequest)).cancel();
	_search = Feed();
	if (!query.isEmpty()) {
		_search.loading = true;
		_searchTimer.callOnce(kSearchDelay);
	} else {
		_searchTimer.cancel();
	}
	restore();
	refresh();
	_scroll->scrollToY(0);
}

void Bar::requestCounts() {
	auto filters = QVector<MTPMessagesFilter>();
	auto tabs = std::vector<int>();
	for (auto i = 0; i != kCount; ++i) {
		if (i != kNotes) {
			filters.push_back(FilterOf(i));
			tabs.push_back(i);
		}
	}
	_api.request(MTPmessages_GetSearchCounters(
		MTP_flags(0),
		_history->peer->input(),
		MTPInputPeer(), // saved_peer_id
		MTPint(), // top_msg_id
		MTP_vector<MTPMessagesFilter>(filters)
	)).done([=](const MTPVector<MTPmessages_SearchCounter> &result) {
		for (const auto &counter : result.v) {
			const auto &data = counter.data();
			for (const auto tab : tabs) {
				if (FilterOf(tab).type() == data.vfilter().type()) {
					_feeds[tab].total = data.vcount().v;
				}
			}
		}
		updateTabs();
	}).handleFloodErrors().send();
}

void Bar::load(int tab) {
	auto &feed = _feeds[tab];
	if (feed.loading || feed.finished) {
		return;
	}
	feed.started = feed.loading = true;
	feed.failed = false;
	const auto done = [=](const MTPmessages_Messages &result) {
		const auto notes = (tab == kNotes);
		add(tab, ApplyPage(_history->peer, result, [=](
				const MTPMessage &message) {
			return message.match([&](const MTPDmessage &data) {
				return !notes || (KindOf(data) == MessageKind::Notes);
			}, [](const auto &) {
				return false;
			});
		}));
	};
	const auto fail = [=] {
		_feeds[tab].loading = false;
		_feeds[tab].failed = true;
		refresh();
	};
	if (tab == kNotes) {
		_api.request(MTPmessages_GetHistory(
			_history->peer->input(),
			MTP_int(feed.offset),
			MTP_int(0), // offset_date
			MTP_int(0), // add_offset
			MTP_int(kPerPage),
			MTP_int(0), // max_id
			MTP_int(0), // min_id
			MTP_long(0) // hash
		)).done(done).fail(fail).handleFloodErrors().send();
	} else {
		_api.request(MTPmessages_Search(
			MTP_flags(0),
			_history->peer->input(),
			MTP_string(),
			MTP_inputPeerEmpty(), // from_id
			MTP_inputPeerEmpty(), // saved_peer_id
			MTPVector<MTPReaction>(),
			MTP_int(0), // top_msg_id
			FilterOf(tab),
			MTP_int(0), // min_date
			MTP_int(0), // max_date
			MTP_int(feed.offset),
			MTP_int(0), // add_offset
			MTP_int(kPerPage),
			MTP_int(0), // max_id
			MTP_int(0), // min_id
			MTP_long(0) // hash
		)).done(done).fail(fail).handleFloodErrors().send();
	}
}

void Bar::add(int tab, MessagesPage &&page) {
	auto &feed = _feeds[tab];
	const auto wasOffset = feed.offset;
	feed.loading = false;
	++feed.pages;
	for (const auto &item : page.items) {
		if (!ranges::contains(feed.items, item)) {
			feed.items.push_back(item);
		}
	}
	feed.offset = page.last;
	feed.finished = !page.received
		|| (page.received >= page.total)
		|| (wasOffset && page.last >= wasOffset);
	if (tab != kNotes) {
		feed.total = std::max(page.total, int(feed.items.size()));
		if (feed.finished) {
			feed.total = int(feed.items.size());
		}
	} else if (!feed.finished
		&& (feed.pages < kNotesAtOnce
			|| (_tab == kNotes && int(feed.items.size()) < kPerPage / 2))) {
		load(kNotes);
	}
	updateTabs();
	if (_tab == tab || !_query.isEmpty()) {
		refresh();
	}
}

void Bar::loadSearch() {
	const auto query = _query;
	if (query.isEmpty()) {
		return;
	}
	_searchApi.request(base::take(_searchRequest)).cancel();
	_searchRequest = _searchApi.request(MTPmessages_Search(
		MTP_flags(0),
		_history->peer->input(),
		MTP_string(query),
		MTP_inputPeerEmpty(), // from_id
		MTP_inputPeerEmpty(), // saved_peer_id
		MTPVector<MTPReaction>(),
		MTP_int(0), // top_msg_id
		MTP_inputMessagesFilterEmpty(),
		MTP_int(0), // min_date
		MTP_int(0), // max_date
		MTP_int(0), // offset_id
		MTP_int(0), // add_offset
		MTP_int(kPerPage),
		MTP_int(0), // max_id
		MTP_int(0), // min_id
		MTP_long(0) // hash
	)).done([=](const MTPmessages_Messages &result) {
		if (_query != query) {
			return;
		}
		auto page = ApplyPage(_history->peer, result);
		_search.items = std::move(page.items);
		_search.loading = false;
		_search.finished = true;
		refresh();
	}).fail([=] {
		if (_query == query) {
			_search.loading = false;
			_search.failed = true;
			refresh();
		}
	}).handleFloodErrors().send();
}

void Bar::itemAdded(not_null<HistoryItem*> item) {
	if (item->isSending()) {
		// Something was written here, show where it goes.
		showChat();
	}
	const auto kind = KindOf(item);
	for (auto i = 0; i != kCount; ++i) {
		auto &feed = _feeds[i];
		if (kKinds[i] != kind || ranges::contains(feed.items, item)) {
			continue;
		}
		if (feed.started) {
			feed.items.insert(begin(feed.items), item);
		}
		if (feed.total >= 0) {
			++feed.total;
		}
		updateTabs();
		refreshLater();
	}
}

void Bar::itemRemoved(not_null<const HistoryItem*> item) {
	auto changed = false;
	const auto remove = [&](Feed &feed) {
		const auto i = ranges::find_if(feed.items, [&](
				not_null<HistoryItem*> other) {
			return (other.get() == item.get());
		});
		if (i != end(feed.items)) {
			feed.items.erase(i);
			if (feed.total > 0) {
				--feed.total;
			}
			changed = true;
		}
	};
	for (auto &feed : _feeds) {
		remove(feed);
	}
	remove(_search);
	if (changed) {
		updateTabs();
		refreshLater();
	}
}

bool Bar::foundLocally(not_null<HistoryItem*> item) const {
	const auto row = MakeListItem(item, KindOf(item));
	const auto text = row.title
		+ ' '
		+ row.text
		+ ' '
		+ SafeText(item->originalText());
	return ranges::all_of(_words, [&](const QString &word) {
		return text.contains(word, Qt::CaseInsensitive);
	});
}

// The server knows all messages, but not the titles and the names.
std::vector<not_null<HistoryItem*>> Bar::found() const {
	auto result = _search.items;
	auto used = base::flat_set<not_null<HistoryItem*>>(
		begin(result),
		end(result));
	for (const auto &feed : _feeds) {
		for (const auto &item : feed.items) {
			if (!used.contains(item) && foundLocally(item)) {
				used.emplace(item);
				result.push_back(item);
			}
		}
	}
	ranges::stable_sort(result, ranges::greater(), &HistoryItem::date);
	return result;
}

ListItem Bar::row(not_null<HistoryItem*> item, int tab) {
	auto result = MakeListItem(item, kKinds[tab]);
	const auto id = item->fullId();
	result.click = [=] { jump(id); };
	return result;
}

void Bar::refreshLater() {
	// Never from inside of a change of a message.
	_refreshTimer.callOnce(1);
}

void Bar::refresh(bool appear) {
	_refreshTimer.cancel();
	if (!organized()) {
		updateTabs();
		_list->setGroups({});
		return;
	}
	auto groups = std::vector<ListGroup>();
	const auto tiles = [](int tab) {
		return (kKinds[tab] == MessageKind::Photos)
			|| (kKinds[tab] == MessageKind::Gifs);
	};
	const auto addByDate = [&](
			const std::vector<not_null<HistoryItem*>> &items,
			int tab) {
		for (const auto &item : items) {
			const auto title = GroupOf(item->date());
			if (groups.empty() || groups.back().title != title) {
				groups.push_back({ .title = title, .tiles = tiles(tab) });
			}
			groups.back().items.push_back(row(item, tab));
		}
	};
	auto loading = false;
	auto failed = false;
	if (_query.isEmpty()) {
		const auto &feed = _feeds[_tab];
		addByDate(feed.items, _tab);
		loading = feed.loading;
		failed = feed.failed;
	} else {
		const auto all = found();
		for (auto i = 0; i != kCount; ++i) {
			auto items = std::vector<not_null<HistoryItem*>>();
			for (const auto &item : all) {
				const auto kind = KindOf(item);
				if (kind == kKinds[i]
					|| (i == kNotes
						&& kind == MessageKind::Other
						&& !item->isService())) {
					items.push_back(item);
				}
			}
			if (_tab == i) {
				addByDate(items, i);
			} else if (_tab == kChat && !items.empty()) {
				auto group = ListGroup{
					.title = NameOf(i),
					.right = QString::number(items.size()),
					.tiles = tiles(i),
				};
				for (const auto &item : items) {
					group.items.push_back(row(item, i));
				}
				groups.push_back(std::move(group));
			}
		}
		loading = _search.loading;
		failed = _search.failed;
	}
	if (failed) {
		_list->setPlaceholder(
			u"Could not load"_q,
			u"Check your internet and try again."_q);
	} else if (loading) {
		_list->setPlaceholder(
			_query.isEmpty() ? u"Loading..."_q : u"Searching..."_q,
			QString());
	} else if (_query.isEmpty()) {
		_list->setPlaceholder(
			u"Nothing here yet"_q,
			u"What you save will show up here by itself."_q);
	} else {
		_list->setPlaceholder(
			u"Nothing found"_q,
			(_tab == kChat)
				? u"Try another word."_q
				: u"Try another word, or press All to look in everything."_q);
	}
	const auto top = _scroll->scrollTop();
	_list->setGroups(std::move(groups), _words, appear);
	if (!appear) {
		_scroll->scrollToY(top);
	}
	updateTabs();
}

void Bar::switchTab(int tab) {
	if (_tab != tab) {
		_activeFrom = activeRect();
		_tab = tab;
		_activeMove.stop();
		_activeMove.start(
			[=] { update(); },
			0.,
			1.,
			kSwitch,
			anim::easeOutCubic);
		_glide.hide();
	}
}

void Bar::switchTo(int tab, bool keepReturn) {
	if (!keepReturn) {
		_return = std::nullopt;
	}
	switchTab(tab);
	if (tab != kChat && !_feeds[tab].started) {
		load(tab);
	} else if (tab != kChat && _feeds[tab].items.empty()) {
		load(tab);
	}
	refresh(true);
	restore();
	_scroll->scrollToY(0);
	ensureTabVisible();
	if (!_searching) {
		_focus();
	}
}

void Bar::jump(FullMsgId id) {
	const auto item = _history->owner().message(id);
	if (!item) {
		return;
	}
	const auto from = Return{ _tab, _query, _scroll->scrollTop() };
	hideSearch();
	switchTo(kChat);
	_return = from;
	_back.setText(from.query.isEmpty()
		? (u"Back to "_q + NameOf(from.tab))
		: u"Back to search"_q);
	layoutTabs();
	_controller->showMessage(item);
}

void Bar::goBack() {
	if (!_return) {
		return;
	}
	const auto to = *base::take(_return);
	if (!to.query.isEmpty()) {
		showSearch();
		_field->setText(to.query);
		_field->setCursorPosition(to.query.size());
		searchChanged();
	}
	switchTo(to.tab);
	_scroll->scrollToY(to.top);
}

void Bar::showMenu(FullMsgId id, QPoint position) {
	const auto item = _history->owner().message(id);
	if (!item) {
		return;
	}
	_menu = base::make_unique_q<Ui::PopupMenu>(
		this,
		st::popupMenuWithIcons);
	const auto kind = KindOf(item);
	const auto link = (kind == MessageKind::Links)
		? LinkOf(item)
		: QString();
	if (!link.isEmpty()) {
		_menu->addAction(u"Open link"_q, [=] {
			UrlClickHandler::Open(link, QVariant::fromValue(
				ClickHandlerContext{
					.itemId = id,
					.sessionWindow = base::make_weak(_controller),
				}));
		}, &st::menuIconLink);
		_menu->addAction(u"Copy link"_q, [=] {
			QGuiApplication::clipboard()->setText(link);
			_controller->showToast(u"Link copied."_q);
		}, &st::menuIconCopy);
	} else if (!item->originalText().empty()) {
		const auto text = item->originalText();
		_menu->addAction(u"Copy text"_q, [=] {
			TextUtilities::SetClipboardText(
				TextForMimeData::Rich(base::duplicate(text)));
			_controller->showToast(u"Text copied."_q);
		}, &st::menuIconCopy);
	}
	_menu->addAction(u"Show in chat"_q, [=] {
		jump(id);
	}, &st::menuIconShowInChat);
	_menu->popup(position);
}

QString Bar::countText(
		int tab,
		const std::vector<not_null<HistoryItem*>> &found) const {
	if (tab == kChat) {
		return QString();
	} else if (!_query.isEmpty()) {
		return QString::number(ranges::count_if(found, [&](
				not_null<HistoryItem*> item) {
			const auto kind = KindOf(item);
			return (kind == kKinds[tab])
				|| (tab == kNotes && kind == MessageKind::Other);
		}));
	}
	const auto &feed = _feeds[tab];
	if (tab == kNotes) {
		return !feed.pages
			? QString()
			: (QLocale().toString(int(feed.items.size()))
				+ (feed.finished ? QString() : u"+"_q));
	}
	return (feed.total >= 0) ? QLocale().toString(feed.total) : QString();
}

void Bar::updateTabs() {
	const auto all = _query.isEmpty()
		? std::vector<not_null<HistoryItem*>>()
		: found();
	_tabs.clear();
	for (auto i = kChat; i != kCount; ++i) {
		const auto total = _feeds[i].total;
		const auto empty = (total == 0) || (total < 0 && i >= kUsual);
		if (i != kChat && empty && _tab != i) {
			continue;
		}
		_tabs.push_back({
			.id = i,
			.name = (i == kChat && !_query.isEmpty())
				? u"All"_q
				: NameOf(i),
			.count = countText(i, all),
		});
	}
	layoutTabs();
	update();
}

void Bar::layoutTabs() {
	_back.setVisible(_return.has_value());
	const auto side = S(12);
	const auto &font = st::semiboldFont;
	const auto &small = st::normalFont;
	const auto place = [&](int padding, bool counts) {
		auto left = side;
		for (auto &tab : _tabs) {
			const auto w = 2 * padding
				+ font->width(tab.name)
				+ ((counts && !tab.count.isEmpty())
					? (S(6) + small->width(tab.count))
					: 0);
			tab.rect = QRect(left, S(6), w, S(32));
			left += w + S(3);
		}
		_tabsWidth = left - S(3) + side;
		return _tabsWidth <= width();
	};
	if (width() > 0
		&& !place(S(12), true)
		&& !place(S(8), true)) {
		for (auto &tab : _tabs) {
			tab.count = QString();
		}
		place(S(8), false);
	}
	setShift(_shift);
	_back.move(
		width() - side - _back.width(),
		(S(kHeight) - S(2) - _back.height()) / 2);
}

void Bar::setShift(int shift) {
	const auto reserved = _return ? (_back.width() + S(12)) : 0;
	const auto now = std::clamp(
		shift,
		0,
		std::max(_tabsWidth + reserved - width(), 0));
	if (_shift != now) {
		_shift = now;
		_glide.hide();
		update();
	}
}

void Bar::ensureTabVisible() {
	const auto i = ranges::find(_tabs, _tab, &Tab::id);
	if (i != end(_tabs)) {
		const auto left = i->rect.x() - S(12);
		const auto right = i->rect.x() + i->rect.width() + S(12);
		if (left < _shift) {
			setShift(left);
		} else if (right > _shift + width()) {
			setShift(right - width());
		}
	}
}

QRectF Bar::activeRect() const {
	const auto i = ranges::find(_tabs, _tab, &Tab::id);
	const auto to = (i != end(_tabs)) ? QRectF(i->rect) : QRectF();
	const auto progress = _activeMove.value(1.);
	if (progress >= 1. || _activeFrom.isEmpty()) {
		return to;
	}
	const auto mix = [&](float64 a, float64 b) {
		return a + (b - a) * progress;
	};
	return QRectF(
		mix(_activeFrom.x(), to.x()),
		to.y(),
		mix(_activeFrom.width(), to.width()),
		to.height());
}

const Bar::Tab *Bar::tabAt(QPoint position) const {
	const auto point = position + QPoint(_shift, 0);
	for (const auto &tab : _tabs) {
		if (tab.rect.contains(point)) {
			return &tab;
		}
	}
	return nullptr;
}

void Bar::resizeEvent(QResizeEvent *e) {
	updateTabs();
	ensureTabVisible();
}

void Bar::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	p.fillRect(e->rect(), st::topBarBg);
	p.fillRect(
		0,
		height() - st::lineWidth,
		width(),
		st::lineWidth,
		SoftAccent(0.12));
	{
		auto hq = PainterHighQualityEnabler(p);
		p.translate(-_shift, 0);
		_glide.paint(p, { _shift * 1., 0. }, SoftAccent(0.08), S(11));
		p.setPen(Qt::NoPen);
		p.setBrush(SoftAccent(0.18));
		p.drawRoundedRect(activeRect(), S(11), S(11));
	}
	const auto &font = st::semiboldFont;
	const auto &small = st::normalFont;
	const auto padding = [&](const Tab &tab) {
		const auto text = font->width(tab.name)
			+ (tab.count.isEmpty() ? 0 : (S(6) + small->width(tab.count)));
		return (tab.rect.width() - text) / 2;
	};
	for (const auto &tab : _tabs) {
		const auto active = (tab.id == _tab);
		const auto left = tab.rect.x() + padding(tab);
		const auto baseline = tab.rect.y()
			+ (tab.rect.height() - font->height) / 2
			+ font->ascent;
		p.setFont(font);
		p.setPen(active ? st::windowActiveTextFg : st::windowSubTextFg);
		p.drawText(left, baseline, tab.name);
		if (!tab.count.isEmpty()) {
			p.setFont(small);
			p.setOpacity(active ? 0.85 : 0.7);
			p.drawText(
				left + font->width(tab.name) + S(6),
				baseline,
				tab.count);
			p.setOpacity(1.);
		}
	}
	if (_return) {
		// The tabs go under the button in a narrow window.
		p.translate(_shift, 0);
		const auto from = _back.x() - S(10);
		p.fillRect(
			from,
			0,
			width() - from,
			height() - st::lineWidth,
			st::topBarBg);
	}
}

void Bar::mouseMoveEvent(QMouseEvent *e) {
	const auto tab = tabAt(e->pos());
	if (tab && tab->id != _tab) {
		_glide.show(
			tab->id - kChat + 1,
			QRectF(tab->rect).translated(-_shift, 0));
	} else {
		_glide.hide();
	}
	setCursor(tab ? style::cur_pointer : style::cur_default);
}

void Bar::mousePressEvent(QMouseEvent *e) {
	if (e->button() != Qt::LeftButton) {
		return;
	} else if (const auto tab = tabAt(e->pos())) {
		const auto id = tab->id;
		if (id == _tab && !organized()) {
			return;
		}
		switchTo(id);
	}
}

void Bar::wheelEvent(QWheelEvent *e) {
	const auto delta = e->angleDelta();
	setShift(_shift - (delta.x() ? delta.x() : delta.y()) / 2);
	e->accept();
}

void Bar::leaveEventHook(QEvent *e) {
	_glide.hide();
	return ChatBar::leaveEventHook(e);
}

} // namespace

base::unique_qptr<ChatBar> MakeBar(
		not_null<QWidget*> bars,
		not_null<QWidget*> page,
		not_null<Window::SessionController*> controller,
		not_null<History*> history,
		Fn<void()> restack,
		Fn<void()> focus) {
	return base::make_unique_q<Bar>(
		bars.get(),
		page,
		controller,
		history,
		std::move(restack),
		std::move(focus));
}

void Open(
		not_null<Window::SessionController*> controller,
		MessageKind kind) {
	const auto i = ranges::find(kKinds, kind);
	const auto tab = (i != end(kKinds)) ? int(i - begin(kKinds)) : kChat;
	controller->showPeerHistory(controller->session().user());
	OpenRequests().fire({ controller, tab });
}

} // namespace Ayra::Saved

namespace Ayra {

base::unique_qptr<ChatBar> MakeChatBar(
		not_null<QWidget*> bars,
		not_null<QWidget*> page,
		not_null<Window::SessionController*> controller,
		not_null<History*> history,
		Fn<void()> restack,
		Fn<void()> focus) {
	if (history->peer->isSelf()) {
		return Saved::MakeBar(
			bars,
			page,
			controller,
			history,
			std::move(restack),
			std::move(focus));
	} else if (CatchUp::Needed(history)) {
		return CatchUp::MakeBar(bars, controller, history);
	}
	return nullptr;
}

} // namespace Ayra
