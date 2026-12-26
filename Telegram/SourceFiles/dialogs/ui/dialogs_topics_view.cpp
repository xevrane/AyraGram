/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "dialogs/ui/dialogs_topics_view.h"

#include "core/ui_integration.h"
#include "data/stickers/data_custom_emoji.h"
#include "data/data_forum.h"
#include "data/data_forum_topic.h"
#include "data/data_peer.h"
#include "data/data_saved_messages.h"
#include "data/data_saved_sublist.h"
#include "data/data_session.h"
#include "dialogs/ui/dialogs_layout.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/effects/ripple_animation.h"
#include "ui/text/text_options.h"
#include "ui/text/text_utilities.h"
#include "ui/painter.h"
#include "ui/power_saving.h"

#include "styles/style_dialogs.h"

namespace Dialogs::Ui {
namespace {

} // namespace

TopicsView::TopicsView(Data::Forum *forum, Data::SavedMessages *monoforum)
: _forum(forum)
, _monoforum(monoforum) {
}

TopicsView::~TopicsView() = default;

bool TopicsView::prepared() const {
	const auto version = _forum
		? _forum->recentTopicsListVersion()
		: _monoforum->recentSublistsListVersion();
	return (_version == version);
}

void TopicsView::prepare(MsgId frontRootId, Fn<void()> customEmojiRepaint) {
	Expects(_forum != nullptr);

	const auto &list = _forum->recentTopics();
	_version = _forum->recentTopicsListVersion();
	_titles.reserve(list.size());
	auto index = 0;
	for (const auto &topic : list) {
		const auto from = begin(_titles) + index;
		const auto key = topic->rootId().bare;
		const auto i = ranges::find(
			from,
			end(_titles),
			key,
			&Title::key);
		if (i != end(_titles)) {
			if (i != from) {
				ranges::rotate(from, i, i + 1);
			}
		} else if (index >= _titles.size()) {
			_titles.emplace_back();
		}
		auto &title = _titles[index++];
		const auto unread = topic->chatListBadgesState().unread;
		if (title.key == key
			&& title.unread == unread
			&& title.version == topic->titleVersion()) {
			continue;
		}
		title.key = key;
		title.version = topic->titleVersion();
		title.unread = unread;
		title.text = topic->title();
	}
	while (_titles.size() > index) {
		_titles.pop_back();
	}
	const auto i = frontRootId
		? ranges::find(_titles, frontRootId.bare, &Title::key)
		: end(_titles);
	_jumpToTopic = (i != end(_titles));
	if (_jumpToTopic) {
		if (i != begin(_titles)) {
			ranges::rotate(begin(_titles), i, i + 1);
		}
		if (!_titles.front().unread) {
			_jumpToTopic = false;
		}
	}
	_allLoaded = _forum->topicsList()->loaded();
}

void TopicsView::prepare(PeerId frontPeerId, Fn<void()> customEmojiRepaint) {
	Expects(_monoforum != nullptr);

	const auto &list = _monoforum->recentSublists();
	_version = _monoforum->recentSublistsListVersion();
	_titles.reserve(list.size());
	auto index = 0;
	for (const auto &sublist : list) {
		const auto from = begin(_titles) + index;
		const auto peer = sublist->sublistPeer();
		const auto key = peer->id.value;
		const auto i = ranges::find(
			from,
			end(_titles),
			key,
			&Title::key);
		if (i != end(_titles)) {
			if (i != from) {
				ranges::rotate(from, i, i + 1);
			}
		} else if (index >= _titles.size()) {
			_titles.emplace_back();
		}
		auto &title = _titles[index++];
		const auto unread = sublist->chatListBadgesState().unread;
		if (title.key == key
			&& title.unread == unread
			&& title.version == peer->nameVersion()) {
			continue;
		}
		title.key = key;
		title.version = peer->nameVersion();
		title.unread = unread;
		title.text = peer->shortName();
	}
	while (_titles.size() > index) {
		_titles.pop_back();
	}
	const auto i = frontPeerId
		? ranges::find(_titles, frontPeerId.value, &Title::key)
		: end(_titles);
	_jumpToTopic = (i != end(_titles));
	if (_jumpToTopic) {
		if (i != begin(_titles)) {
			ranges::rotate(begin(_titles), i, i + 1);
		}
		if (!_titles.front().unread) {
			_jumpToTopic = false;
		}
	}
	_allLoaded = _monoforum->chatsList()->loaded();
}

int TopicsView::paintChip(
		Painter &p,
		const QRect &geometry,
		const PaintContext &context) {
	const auto &font = st::dialogsTopicChipFont;
	const auto padding = st::dialogsTopicChipPadding;
	const auto available = (geometry.width() * 9) / 20 - 2 * padding;
	if (_titles.empty() || available < font->elidew * 2) {
		clearTopicJumpGeometry();
		return 0;
	}
	const auto &front = _titles.front();
	const auto text = font->elided(front.text, available);
	const auto width = font->width(text) + 2 * padding;
	const auto height = context.st->topicsHeight;
	const auto chip = QRect(
		geometry.x(),
		geometry.y() + (geometry.height() - height) / 2,
		width,
		height);
	const auto radius = st::forumDialogJumpRadius;
	{
		auto hq = PainterHighQualityEnabler(p);
		auto bg = st::dialogsTextFg->c;
		bg.setAlphaF(context.topicJumpSelected ? 0.28 : 0.16);
		p.setPen(Qt::NoPen);
		p.setBrush(bg);
		p.drawRoundedRect(chip, radius, radius);
	}
	if (!_jumpToTopic || context.active) {
		clearTopicJumpGeometry();
	} else if (!changeTopicJumpGeometry({ 0, chip })) {
		auto color = st::dialogsTextFg->c;
		color.setAlpha(color.alpha() / 5);
		paintRipple(p, 0, 0, context.width, &color);
	}
	p.setFont(font);
	p.setPen(front.unread
		? st::dialogsTextFgService
		: st::dialogsTextFgOver);
	p.drawText(
		chip.x() + padding,
		chip.y() + (height - font->height) / 2 + font->ascent,
		text);
	return width + st::dialogsTopicChipSkip;
}

bool TopicsView::changeTopicJumpGeometry(JumpToLastGeometry geometry) {
	if (_lastTopicJumpGeometry != geometry) {
		_lastTopicJumpGeometry = geometry;
		return true;
	}
	return false;
}

void TopicsView::clearTopicJumpGeometry() {
	changeTopicJumpGeometry({});
}

bool TopicsView::isInTopicJumpArea(int x, int y) const {
	return _lastTopicJumpGeometry.area1.contains(x, y)
		|| _lastTopicJumpGeometry.area2.contains(x, y);
}

void TopicsView::addTopicJumpRipple(
		QPoint origin,
		not_null<TopicJumpCache*> topicJumpCache,
		Fn<void()> updateCallback) {
	auto mask = topicJumpRippleMask(topicJumpCache);
	if (mask.isNull()) {
		return;
	}
	_ripple = std::make_unique<Ui::RippleAnimation>(
		st::dialogsRipple,
		std::move(mask),
		std::move(updateCallback));
	_ripple->add(origin);
}

void TopicsView::stopLastRipple() {
	if (_ripple) {
		_ripple->lastStop();
	}
}

void TopicsView::clearRipple() {
	_ripple = nullptr;
}

void TopicsView::paintRipple(
		QPainter &p,
		int x,
		int y,
		int outerWidth,
		const QColor *colorOverride) const {
	if (_ripple) {
		_ripple->paint(p, x, y, outerWidth, colorOverride);
		if (_ripple->empty()) {
			_ripple.reset();
		}
	}
}

QImage TopicsView::topicJumpRippleMask(
		not_null<TopicJumpCache*> topicJumpCache) const {
	const auto &st = st::forumDialogRow;
	const auto area1 = _lastTopicJumpGeometry.area1;
	if (area1.isEmpty()) {
		return QImage();
	}
	const auto area2 = _lastTopicJumpGeometry.area2;
	const auto drawer = [&](QPainter &p) {
		const auto white = style::complex_color([] { return Qt::white; });
		// p.setOpacity(.1);
		FillJumpToLastPrepared(p, {
			.st = &st,
			.corners = &topicJumpCache->rippleMask,
			.bg = white.color(),
			.prepared = _lastTopicJumpGeometry,
		});
	};
	return Ui::RippleAnimation::MaskByDrawer(
		QRect(0, 0, 1, 1).united(area1).united(area2).size(),
		false,
		drawer);
}

void FillJumpToLastPrepared(QPainter &p, JumpToLastPrepared context) {
	auto &normal = context.corners->normal;
	auto &inverted = context.corners->inverted;
	auto &small = context.corners->small;
	const auto radius = st::forumDialogJumpRadius;
	const auto &bg = context.bg;
	const auto area1 = context.prepared.area1;
	const auto area2 = context.prepared.area2;
	if (area2.isNull()) {
		if (normal.p[0].isNull()) {
			normal = Ui::PrepareCornerPixmaps(radius, bg);
		}
		Ui::FillRoundRect(p, area1, bg, normal);
		return;
	}
	const auto width1 = area1.width();
	const auto width2 = area2.width();
	const auto delta = std::abs(width1 - width2);
	const auto h1 = context.st->topicsHeight;
	const auto h2 = st::normalFont->height;
	const auto hmin = std::min(h1, h2);
	const auto wantedInvertedRadius = hmin - radius;
	const auto invertedr = std::min(wantedInvertedRadius, delta / 2);
	const auto smallr = std::min(radius, delta - invertedr);
	const auto smallkey = (width1 < width2) ? smallr : (-smallr);
	if (normal.p[0].isNull()) {
		normal = Ui::PrepareCornerPixmaps(radius, bg);
	}
	if (inverted.p[0].isNull()
		|| context.corners->invertedRadius != invertedr) {
		context.corners->invertedRadius = invertedr;
		inverted = Ui::PrepareInvertedCornerPixmaps(invertedr, bg);
	}
	if (smallr != radius
		&& (small.isNull() || context.corners->smallKey != smallkey)) {
		context.corners->smallKey = smallr;
		auto pixmaps = Ui::PrepareCornerPixmaps(smallr, bg);
		small = pixmaps.p[(width1 < width2) ? 1 : 3];
	}
	auto no1 = normal;
	no1.p[2] = QPixmap();
	if (width1 < width2) {
		no1.p[3] = QPixmap();
	} else if (smallr != radius) {
		no1.p[3] = small;
	}
	Ui::FillRoundRect(p, area1, bg, no1);
	if (width1 < width2) {
		p.drawPixmap(
			area1.x() + width1,
			area1.y() + area1.height() - invertedr,
			inverted.p[3]);
	}
	auto no2 = normal;
	no2.p[0] = QPixmap();
	if (width2 < width1) {
		no2.p[1] = QPixmap();
	} else if (smallr != radius) {
		no2.p[1] = small;
	}
	Ui::FillRoundRect(p, area2, bg, no2);
	if (width2 < width1) {
		p.drawPixmap(
			area2.x() + width2,
			area2.y(),
			inverted.p[0]);
	}
}

} // namespace Dialogs::Ui
