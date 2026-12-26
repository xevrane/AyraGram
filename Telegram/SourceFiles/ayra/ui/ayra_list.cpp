// AyraGram: one list for quick jump, catch up and saved messages.
#include "ayra/ui/ayra_list.h"

#include "ayra/ui/ayra_chat_lock.h"
#include "data/data_document.h"
#include "data/data_document_media.h"
#include "data/data_peer.h"
#include "data/data_photo.h"
#include "data/data_photo_media.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/image/image.h"
#include "ui/image/image_prepare.h"
#include "ui/painter.h"
#include "ui/empty_userpic.h"
#include "ui/layers/box_content.h"
#include "styles/style_basic.h"
#include "styles/style_layers.h"
#include "styles/style_widgets.h"

#include <QtGui/QContextMenuEvent>

namespace Ayra {
namespace {

constexpr auto kAppear = crl::time(200);
constexpr auto kPicturesPerFrame = crl::time(4);

const auto kTextOptions = TextParseOptions{
	TextParseMarkdown | TextParseColorized,
	0,
	0,
	Qt::LayoutDirectionAuto,
};

[[nodiscard]] int S(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] QImage PrepareThumb(
		const QImage &from,
		QSize size,
		int radius,
		bool blur) {
	const auto ratio = style::DevicePixelRatio();
	const auto real = size * ratio;
	auto scaled = from.scaled(
		real,
		Qt::KeepAspectRatioByExpanding,
		Qt::SmoothTransformation);
	if (blur) {
		scaled = Images::Blur(
			std::move(scaled).convertToFormat(
				QImage::Format_ARGB32_Premultiplied));
	}
	auto result = QImage(real, QImage::Format_ARGB32_Premultiplied);
	result.fill(Qt::transparent);
	{
		auto p = QPainter(&result);
		auto hq = PainterHighQualityEnabler(p);
		const auto shift = QPoint(
			(real.width() - scaled.width()) / 2,
			(real.height() - scaled.height()) / 2);
		auto brush = QBrush(scaled);
		brush.setTransform(QTransform::fromTranslate(shift.x(), shift.y()));
		p.setPen(Qt::NoPen);
		p.setBrush(brush);
		p.drawRoundedRect(
			QRect(QPoint(), real),
			radius * ratio,
			radius * ratio);
	}
	result.setDevicePixelRatio(ratio);
	return result;
}

} // namespace

struct List::Cell {
	ListItem data;
	QRect rect;
	bool tile = false;

	Ui::Text::String title;
	Ui::Text::String text;
	Ui::Text::String right;
	bool prepared = false;

	Ui::PeerUserpicView userpic;
	std::shared_ptr<Data::PhotoMedia> photo;
	std::shared_ptr<Data::DocumentMedia> document;
	QImage thumb;
	bool thumbReady = false;
};

struct List::Header {
	QString title;
	QString right;
	QRect rect;
	QRect panel;
	int from = 0;
	int till = 0;
	bool tiles = false;
};

int CardWidth(not_null<Ui::BoxContent*> box) {
	const auto window = box->getDelegate()->outerContainer()->width();
	return std::clamp(window - 2 * S(12), S(300), S(560));
}

QColor SoftAccent(float64 alpha) {
	auto result = st::windowActiveTextFg->c;
	result.setAlphaF(alpha);
	return result;
}

QString PeerTitle(not_null<PeerData*> peer) {
	return ChatLock::Hidden(peer)
		? ChatLock::HiddenName()
		: peer->isSelf()
		? tr::lng_saved_messages(tr::now)
		: peer->name();
}

QString CountText(int count, const QString &one) {
	return QLocale().toString(count)
		+ ' '
		+ one
		+ (count == 1 ? QString() : u"s"_q);
}

List::List(QWidget *parent, not_null<Main::Session*> session)
: RpWidget(parent)
, _session(session)
, _side(S(12))
, _glide([=](QRect rect) { update(rect); }) {
	setMouseTracking(true);
	_session->downloaderTaskFinished() | rpl::on_next([=] {
		for (const auto &cell : _cells) {
			if ((cell.photo || cell.document || cell.data.peer)
				&& !cell.thumbReady
				&& cell.rect.y() < _visibleBottom
				&& cell.rect.y() + cell.rect.height() > _visibleTop) {
				update(cell.rect);
			}
		}
	}, lifetime());
}

List::~List() = default;

int List::count() const {
	return int(_cells.size());
}

void List::setSidePadding(int padding) {
	_side = padding;
}

void List::setPlaceholder(const QString &title, const QString &about) {
	if (_emptyTitle != title || _emptyAbout != about) {
		_emptyTitle = title;
		_emptyAbout = about;
		if (_cells.empty()) {
			update();
		}
	}
}

void List::setGroups(
		std::vector<ListGroup> groups,
		const QStringList &words,
		bool appear) {
	_glide.hide();
	_selected = _pressed = -1;
	_words = words;
	_cells.clear();
	_headers.clear();
	for (auto &group : groups) {
		if (group.items.empty()) {
			continue;
		}
		const auto from = int(_cells.size());
		for (auto &item : group.items) {
			_cells.push_back({
				.data = std::move(item),
				.tile = group.tiles,
			});
		}
		_headers.push_back({
			.title = group.title,
			.right = group.right,
			.from = from,
			.till = int(_cells.size()),
			.tiles = group.tiles,
		});
	}
	if (width() > 0) {
		resizeToWidth(width());
	}
	_appear.stop();
	if (appear && !anim::Disabled()) {
		_appear.start(
			[=] { update(); },
			0.,
			1.,
			kAppear,
			anim::easeOutCubic);
	}
	setAccessibleName(_headers.empty() ? _emptyTitle : QString());
	update();
}

int List::resizeGetHeight(int newWidth) {
	if (_cells.empty()) {
		return S(210); // The words about an empty list.
	}
	const auto inner = std::max(newWidth - 2 * _side, S(120));
	auto y = S(4);
	for (auto &header : _headers) {
		if (!header.title.isEmpty()) {
			header.rect = QRect(_side, y, inner, S(36));
			y += S(36);
		}
		const auto top = y;
		if (header.tiles) {
			const auto skip = S(6);
			const auto columns = std::max((inner + skip) / S(134), 3);
			const auto side = (inner - (columns - 1) * skip) / columns;
			for (auto i = header.from; i != header.till; ++i) {
				const auto index = i - header.from;
				_cells[i].rect = QRect(
					_side + (index % columns) * (side + skip),
					top + (index / columns) * (side + skip),
					side,
					side);
				_cells[i].thumbReady = false;
			}
			const auto rows = (header.till - header.from + columns - 1)
				/ columns;
			y += rows * (side + skip) - skip;
		} else {
			y += S(4);
			for (auto i = header.from; i != header.till; ++i) {
				_cells[i].rect = QRect(
					_side + S(4),
					y,
					inner - 2 * S(4),
					S(56));
				y += S(56);
			}
			y += S(4);
		}
		header.panel = QRect(_side, top, inner, y - top);
		y += S(10);
	}
	return y + S(4);
}

void List::visibleTopBottomUpdated(int top, int bottom) {
	_visibleTop = top;
	_visibleBottom = bottom;
	const auto screen = bottom - top;
	release(top - 2 * screen, bottom + 2 * screen);
	if (_nearEnd && bottom + 2 * screen > height()) {
		_nearEnd();
	}
}

// Keeps in memory only the pictures around the visible part.
void List::release(int from, int till) {
	for (auto &cell : _cells) {
		if (cell.rect.y() + cell.rect.height() < from
			|| cell.rect.y() > till) {
			cell.photo = nullptr;
			cell.document = nullptr;
			cell.userpic = {};
			cell.thumb = QImage();
			cell.thumbReady = false;
			if (cell.prepared) {
				cell.title = Ui::Text::String();
				cell.text = Ui::Text::String();
				cell.right = Ui::Text::String();
				cell.prepared = false;
			}
		}
	}
}

Ui::Text::String List::prepare(
		const QString &text,
		const style::TextStyle &st) const {
	auto marked = TextWithEntities{ text };
	auto ranges = std::vector<std::pair<int, int>>();
	for (const auto &word : _words) {
		auto found = -1;
		for (auto i = 0; !word.isEmpty();) {
			i = text.indexOf(word, i, Qt::CaseInsensitive);
			if (i < 0) {
				break;
			} else if (!i || !text[i - 1].isLetterOrNumber()) {
				found = i;
				break;
			} else if (found < 0) {
				found = i;
			}
			++i;
		}
		if (found >= 0) {
			ranges.push_back({ found, found + int(word.size()) });
		}
	}
	ranges::sort(ranges);
	auto last = 0;
	for (const auto &[from, till] : ranges) {
		const auto start = std::max(from, last);
		if (till > start) {
			marked.entities.push_back(
				EntityInText(EntityType::Colorized, start, till - start));
			last = till;
		}
	}
	auto result = Ui::Text::String(S(40));
	result.setMarkedText(st, marked, kTextOptions);
	return result;
}

bool List::paintPicture(Painter &p, Cell &cell, QRect rect, int radius) {
	auto &data = cell.data;
	if (!cell.thumbReady
		&& (crl::now() - _paintStarted > kPicturesPerFrame)) {
		// Many new pictures at once, leave the others to the next frame.
		crl::on_main(this, [=] { update(rect); });
	} else if (!cell.thumbReady) {
		auto image = (Image*)nullptr;
		auto small = false;
		if (data.photo) {
			if (!cell.photo) {
				cell.photo = data.photo->createMediaView();
				if (!data.blurred) {
					cell.photo->wanted(
						Data::PhotoSize::Thumbnail,
						data.origin);
				}
			}
			if (!data.blurred) {
				image = cell.photo->image(Data::PhotoSize::Thumbnail);
				if (!image) {
					image = cell.photo->image(Data::PhotoSize::Large);
				}
			}
			if (!image) {
				small = true;
				image = cell.photo->thumbnailInline();
			}
		} else if (data.document) {
			if (!cell.document) {
				cell.document = data.document->createMediaView();
				if (!data.blurred) {
					cell.document->thumbnailWanted(data.origin);
				}
			}
			image = data.blurred ? nullptr : cell.document->thumbnail();
			if (!image) {
				small = true;
				image = cell.document->thumbnailInline();
			}
		}
		if (image && (!small || cell.thumb.isNull())) {
			cell.thumb = PrepareThumb(
				image->original(),
				rect.size(),
				radius,
				small);
		}
		if ((image && !small) || data.blurred) {
			cell.thumbReady = true;
			cell.photo = nullptr;
			cell.document = nullptr;
		}
	}
	if (cell.thumb.isNull()) {
		return false;
	}
	p.drawImage(rect, cell.thumb);
	return true;
}

void List::paintTile(Painter &p, Cell &cell) {
	const auto radius = S(12);
	const auto rect = cell.rect;
	if (!paintPicture(p, cell, rect, radius)) {
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(SoftAccent(0.1));
		p.drawRoundedRect(rect, radius, radius);
	}
	const auto &badge = cell.data.badge;
	if (badge.isEmpty()) {
		return;
	}
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	if (badge.startsWith('+')) {
		p.setBrush(QColor(0, 0, 0, 140));
		p.drawRoundedRect(rect, radius, radius);
		p.setFont(st::boxTitleFont);
		p.setPen(Qt::white);
		p.drawText(rect, badge, style::al_center);
	} else {
		const auto &font = st::normalFont;
		const auto box = QRect(
			rect.x() + S(6),
			rect.y() + rect.height() - S(6) - S(20),
			font->width(badge) + S(12),
			S(20));
		p.setBrush(QColor(0, 0, 0, 150));
		p.drawRoundedRect(box, S(7), S(7));
		p.setFont(font);
		p.setPen(Qt::white);
		p.drawText(box, badge, style::al_center);
	}
}

void List::paintRow(Painter &p, Cell &cell, bool selected) {
	auto &data = cell.data;
	if (!cell.prepared) {
		cell.prepared = true;
		cell.title = prepare(
			data.title,
			data.note ? st::defaultTextStyle : st::semiboldTextStyle);
		cell.text = prepare(data.text, st::defaultTextStyle);
		cell.right = Ui::Text::String(st::defaultTextStyle, data.right);
	}
	const auto rect = cell.rect;
	const auto side = S(40);
	const auto lead = QRect(
		rect.x() + S(10),
		rect.y() + (rect.height() - side) / 2,
		side,
		side);
	if (const auto peer = data.peer) {
		if (ChatLock::Hidden(peer)) {
			ChatLock::PaintUserpic(p, lead.x(), lead.y(), side);
		} else if (peer->isSelf()) {
			Ui::EmptyUserpic::PaintSavedMessages(
				p,
				lead.x(),
				lead.y(),
				width(),
				side);
		} else {
			peer->paintUserpicLeft(
				p,
				cell.userpic,
				lead.x(),
				lead.y(),
				width(),
				side);
		}
	} else if (!(data.photo || data.document)
		|| !paintPicture(p, cell, lead, S(11))) {
		{
			auto hq = PainterHighQualityEnabler(p);
			p.setPen(Qt::NoPen);
			p.setBrush(SoftAccent(0.14));
			p.drawRoundedRect(lead, S(11), S(11));
		}
		if (data.icon) {
			data.icon->paintInCenter(p, lead, st::windowActiveTextFg->c);
		}
	}
	const auto left = lead.x() + side + S(12);
	auto right = rect.x() + rect.width() - S(12);
	const auto &font = st::normalFont;
	const auto middle = rect.y() + (rect.height() - font->height) / 2;
	if (selected && !data.hover.isEmpty()) {
		const auto w = st::semiboldFont->width(data.hover);
		p.setFont(st::semiboldFont);
		p.setPen(st::windowActiveTextFg);
		p.drawText(right - w, middle + font->ascent, data.hover);
		right -= w + S(12);
	} else {
		if (!data.badge.isEmpty()) {
			const auto h = S(20);
			const auto w = std::max(
				st::semiboldFont->width(data.badge) + S(12),
				h);
			const auto box = QRect(
				right - w,
				rect.y() + (rect.height() - h) / 2,
				w,
				h);
			auto hq = PainterHighQualityEnabler(p);
			p.setPen(Qt::NoPen);
			p.setBrush(SoftAccent(0.2));
			p.drawRoundedRect(box, h / 2., h / 2.);
			p.setFont(st::semiboldFont);
			p.setPen(st::windowActiveTextFg);
			p.drawText(box, data.badge, style::al_center);
			right -= w + S(12);
		}
		if (!data.right.isEmpty()) {
			const auto w = std::min(cell.right.maxWidth(), rect.width() / 3);
			p.setPen(st::windowSubTextFg);
			cell.right.drawLeftElided(p, right - w, middle, w, width());
			right -= w + S(12);
		}
	}
	const auto available = right - left;
	if (available <= 0) {
		return;
	}
	const auto draw = [&](
			const Ui::Text::String &text,
			int top,
			int lines) {
		text.draw(p, {
			.position = { left, top },
			.outerWidth = width(),
			.availableWidth = available,
			.palette = &st::defaultTextPalette,
			.elisionLines = lines,
		});
	};
	const auto line = st::semiboldFont->height;
	p.setPen(st::windowFg);
	if (data.text.isEmpty()) {
		const auto lines = (data.note && cell.title.maxWidth() > available)
			? 2
			: 1;
		draw(
			cell.title,
			rect.y() + (rect.height() - lines * line) / 2,
			lines);
	} else {
		const auto top = rect.y()
			+ (rect.height() - 2 * line - S(1)) / 2;
		draw(cell.title, top, 1);
		p.setPen(st::windowSubTextFg);
		draw(cell.text, top + line + S(1), 1);
	}
}

void List::paintEvent(QPaintEvent *e) {
	auto p = Painter(this);
	_paintStarted = crl::now();
	const auto clip = e->rect();
	if (_cells.empty()) {
		if (_emptyTitle.isEmpty()) {
			return;
		}
		const auto top = std::min(S(70), std::max(height() / 3, S(10)));
		p.setFont(st::semiboldFont);
		p.setPen(st::windowFg);
		p.drawText(
			QRect(0, top, width(), st::semiboldFont->height),
			_emptyTitle,
			style::al_center);
		p.setFont(st::normalFont);
		p.setPen(st::windowSubTextFg);
		p.drawText(
			QRect(
				S(24),
				top + st::semiboldFont->height + S(4),
				width() - S(48),
				3 * st::normalFont->height),
			_emptyAbout,
			QTextOption(Qt::AlignHCenter | Qt::AlignTop));
		return;
	}
	const auto appear = _appear.value(1.);
	if (appear < 1.) {
		p.setOpacity(appear);
		p.translate(0, (1. - appear) * S(10));
	}
	const auto reach = clip.marginsAdded({ 0, S(10), 0, S(10) });
	for (const auto &header : _headers) {
		if (header.rect.intersects(reach)) {
			const auto baseline = header.rect.y()
				+ (header.rect.height() - st::semiboldFont->height) / 2
				+ st::semiboldFont->ascent;
			p.setFont(st::semiboldFont);
			p.setPen(st::windowFg);
			p.drawText(header.rect.x() + S(4), baseline, header.title);
			if (!header.right.isEmpty()) {
				p.setFont(st::normalFont);
				p.setPen(st::windowSubTextFg);
				p.drawText(
					header.rect.x()
						+ header.rect.width()
						- S(4)
						- st::normalFont->width(header.right),
					baseline,
					header.right);
			}
		}
		if (!header.panel.intersects(reach)) {
			continue;
		}
		if (!header.tiles) {
			auto hq = PainterHighQualityEnabler(p);
			p.setPen(Qt::NoPen);
			p.setBrush(SoftAccent(0.06));
			p.drawRoundedRect(header.panel, S(16), S(16));
			if (_glide.touches(header.panel)) {
				p.save();
				p.setClipRect(header.panel, Qt::IntersectClip);
				_glide.paint(p, {}, SoftAccent(0.14), S(12));
				p.restore();
			}
		}
		// The rows go from top to bottom, find the first one to paint.
		const auto from = begin(_cells) + header.from;
		const auto till = begin(_cells) + header.till;
		auto i = std::lower_bound(from, till, reach.y(), [](
				const Cell &cell,
				int top) {
			return cell.rect.y() + cell.rect.height() < top;
		});
		for (; i != till; ++i) {
			if (i->rect.y() > reach.y() + reach.height()) {
				break;
			} else if (!i->rect.intersects(reach)) {
				continue;
			} else if (header.tiles) {
				paintTile(p, *i);
			} else {
				paintRow(p, *i, (i - begin(_cells)) == _selected);
			}
		}
		if (header.tiles && _glide.touches(header.panel)) {
			auto hq = PainterHighQualityEnabler(p);
			const auto line = S(3);
			auto color = st::windowActiveTextFg->c;
			color.setAlphaF(_glide.opacity());
			p.setPen(QPen(color, line));
			p.setBrush(Qt::NoBrush);
			const auto half = line / 2.;
			p.drawRoundedRect(
				_glide.current().marginsRemoved({ half, half, half, half }),
				S(12) - half,
				S(12) - half);
		}
	}
}

int List::cellAt(QPoint position) const {
	for (const auto &header : _headers) {
		if (!header.panel.contains(position)) {
			continue;
		}
		for (auto i = header.from; i != header.till; ++i) {
			if (_cells[i].rect.contains(position)) {
				return i;
			}
		}
		return -1;
	}
	return -1;
}

void List::setSelected(int index, bool scroll) {
	if (_selected != index) {
		const auto refresh = [&](int which) {
			if (which >= 0 && which < count()) {
				update(_cells[which].rect);
			}
		};
		refresh(_selected);
		_selected = index;
		refresh(_selected);
	}
	if (index < 0) {
		_glide.hide();
		return;
	}
	const auto rect = _cells[index].rect;
	_glide.show(index + 1, rect);
	if (scroll && _ensureVisible) {
		const auto first = ranges::contains(_headers, index, &Header::from);
		_ensureVisible(
			std::max(rect.y() - (first ? S(44) : S(8)), 0),
			rect.y() + rect.height() + S(12));
	}
}

void List::choose(int index) {
	_keepSelected = true;
	_lastMouse = QCursor::pos();
	setSelected(std::clamp(index, -1, count() - 1), true);
}

void List::move(int delta) {
	if (_cells.empty()) {
		return;
	}
	const auto next = (_selected < 0)
		? (delta > 0 ? 0 : (count() - 1))
		: (_selected + delta);
	choose((std::abs(delta) == 1)
		? ((next + count()) % count())
		: std::clamp(next, 0, count() - 1));
}

bool List::activate() {
	if (_selected < 0 || _selected >= count()) {
		return false;
	}
	// The click can destroy this list.
	if (const auto click = _cells[_selected].data.click) {
		click();
	}
	return true;
}

void List::mouseMoveEvent(QMouseEvent *e) {
	const auto global = e->globalPosition().toPoint();
	if (_lastMouse == global) {
		return; // Only the content has moved, not the mouse.
	}
	_lastMouse = global;
	const auto index = cellAt(e->pos());
	if (index >= 0 || !_keepSelected) {
		setSelected(index, false);
	}
	setCursor(index >= 0 ? style::cur_pointer : style::cur_default);
}

void List::mousePressEvent(QMouseEvent *e) {
	if (e->button() == Qt::LeftButton) {
		_pressed = cellAt(e->pos());
		if (_pressed >= 0) {
			setSelected(_pressed, false);
		}
	}
}

void List::mouseReleaseEvent(QMouseEvent *e) {
	const auto pressed = std::exchange(_pressed, -1);
	if (e->button() == Qt::LeftButton
		&& pressed >= 0
		&& pressed == cellAt(e->pos())) {
		setSelected(pressed, false);
		activate();
	}
}

void List::contextMenuEvent(QContextMenuEvent *e) {
	const auto index = cellAt(e->pos());
	if (index >= 0 && _menu && _cells[index].data.id) {
		_menu(_cells[index].data.id, e->globalPos());
	}
}

void List::leaveEventHook(QEvent *e) {
	if (!_keepSelected) {
		setSelected(-1, false);
	}
	return RpWidget::leaveEventHook(e);
}

TextPill::TextPill(QWidget *parent, const QString &text, Look look)
: AbstractButton(parent)
, _look(look) {
	setText(text);
}

void TextPill::setText(const QString &text) {
	_text = text;
	resize(
		st::semiboldFont->width(text) + S(_look == Look::Quiet ? 22 : 30),
		S(34));
	setAccessibleName(text);
	update();
}

void TextPill::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	const auto over = _over.value((isOver() || isDown()) ? 1. : 0.);
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	if (_look == Look::Full) {
		p.setBrush(anim::color(
			st::activeButtonBg,
			st::activeButtonBgOver,
			over));
	} else {
		const auto base = (_look == Look::Soft) ? 0.16 : 0.;
		p.setBrush(SoftAccent(base + 0.1 * over));
	}
	p.drawRoundedRect(rect(), S(11), S(11));
	p.setFont(st::semiboldFont);
	p.setPen((_look == Look::Full)
		? st::activeButtonFg->c
		: (_look == Look::Soft)
		? st::windowActiveTextFg->c
		: anim::color(st::windowSubTextFg, st::windowActiveTextFg, over));
	p.drawText(rect(), _text, style::al_center);
}

void TextPill::onStateChanged(State was, StateChangeSource source) {
	const auto now = isOver() || isDown();
	const auto before = (was & StateFlag::Over) || (was & StateFlag::Down);
	if (now != bool(before)) {
		_over.start(
			[=] { update(); },
			now ? 0. : 1.,
			now ? 1. : 0.,
			st::universalDuration);
	}
}

} // namespace Ayra
