// AyraGram: the screen shown when no chat is open.
#include "ayra/ui/ayra_empty_chat.h"

#include "ayra/ayra_features.h"
#include "ayra/ui/ayra_tint.h"
#include "base/call_delayed.h"
#include "core/shortcuts.h"
#include "lang/lang_keys.h"
#include "ui/painter.h"
#include "styles/style_dialogs.h"
#include "styles/style_menu_icons.h"

#include <QtGui/QCursor>
#include <QtGui/QPainterPath>

#include <cmath>

namespace Ayra {
namespace {

constexpr auto kFade = crl::time(180);
constexpr auto kReveal = crl::time(320);

constexpr auto kLogo = 72;
constexpr auto kLogoSkip = 22;
constexpr auto kTitleHeight = 30;
constexpr auto kAboutTop = 6;
constexpr auto kAboutHeight = 20;
constexpr auto kAboutSkip = 28;
constexpr auto kCardWidth = 380;
constexpr auto kCardPadding = 6;
constexpr auto kCardRadius = 18;
constexpr auto kRowHeight = 48;
constexpr auto kRowRadius = 12;
constexpr auto kRowPadding = 14;
constexpr auto kShift = 14;

constexpr auto kLookEach = crl::time(50);
constexpr auto kBlinkEach = crl::time(3300);
constexpr auto kSleepAfter = crl::time(7000);
constexpr auto kDreamFor = crl::time(12000);
constexpr auto kPi = 3.14159265358979323846;
constexpr auto kCatFur = QColor(0x0a, 0x09, 0x0d);
constexpr auto kCatBack = QColor(0xb5, 0xa0, 0xfc);

[[nodiscard]] int S(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] bool Dark() {
	return st::windowBg->c.lightness() < 128;
}

[[nodiscard]] Shortcuts::Command CommandFor(int index) {
	using Command = Shortcuts::Command;
	return (index == 0)
		? Command::Search
		: (index == 1)
		? Command::ShowContacts
		: (index == 2)
		? Command::ChatSelf
		: Command::QuickJump;
}

[[nodiscard]] bool WithCat() {
	return Features::Get().cat.current();
}

// Quick jump is the last one.
[[nodiscard]] int Rows() {
	return Features::Get().quickJump.current() ? 4 : 3;
}

[[nodiscard]] int HeadHeight() {
	return (WithCat() ? (S(kLogo) + S(kLogoSkip)) : 0)
		+ S(kTitleHeight)
		+ S(kAboutTop)
		+ S(kAboutHeight)
		+ S(kAboutSkip);
}

[[nodiscard]] QPainterPath Arc(QPointF from, QPointF middle, float64 width) {
	auto path = QPainterPath(from);
	path.quadTo(from + middle, from + QPointF(width, 0));
	return path;
}

} // namespace

QPainterPath CatHead() {
	auto path = QPainterPath(QPointF(20, 26));
	path.cubicTo(21, 14, 27, 10, 32, 14);
	path.lineTo(42, 23);
	path.cubicTo(47, 21.5, 53, 21.5, 58, 23);
	path.lineTo(68, 14);
	path.cubicTo(73, 10, 79, 14, 80, 26);
	path.lineTo(80.5, 38);
	path.cubicTo(90, 48, 91, 62, 84, 72);
	path.cubicTo(82, 75, 80, 77, 79, 78);
	path.cubicTo(79, 82, 81, 84, 81, 86);
	path.cubicTo(81, 89, 76, 88, 71, 84);
	path.cubicTo(58, 88, 40, 87, 28, 81);
	path.cubicTo(10, 73, 6, 52, 19, 38);
	path.closeSubpath();
	return path;
}

EmptyChat::EmptyChat(QWidget *parent)
: RpWidget(parent)
, _lookTimer([=] { look(); })
, _blinkTimer([=] { blink(); })
, _moving([=](crl::time now) {
	const auto passed = std::min(now - _movingLast, crl::time(64));
	_movingLast = now;
	const auto left = std::exp(-float64(passed) / 70.);
	_eyes = _eyesTo + (_eyes - _eyesTo) * left;
	updateCat();
	if ((_eyes - _eyesTo).manhattanLength() < 0.02) {
		_eyes = _eyesTo;
		return false;
	}
	return !anim::Disabled();
}) {
	setMouseTracking(true);
	setAttribute(Qt::WA_OpaquePaintEvent);
	style::PaletteChanged() | rpl::on_next([=] {
		_background = QImage();
		update();
	}, lifetime());
	auto &features = Features::Get();
	features.glow.changes() | rpl::on_next([=] {
		_background = QImage();
		update();
	}, lifetime());
	rpl::merge(
		features.cat.changes(),
		features.quickJump.changes()
	) | rpl::on_next([=] {
		setSelected(-1);
		update();
	}, lifetime());
	shownValue() | rpl::filter(
		!rpl::mappers::_1
	) | rpl::on_next([=] {
		// A picture of the whole chat area, not needed while hidden.
		_background = QImage();
	}, lifetime());
	hide();
}

void EmptyChat::reveal() {
	if (!_revealed) {
		_revealed = true;
		_reveal.start(
			[=] { update(); },
			0.,
			1.,
			kReveal,
			anim::easeOutCubic);
		_cursor = QCursor::pos();
		_cursorMoved = crl::now();
		_awake = _winked = true;
		_eyes = _eyesTo = QPointF();
		_sleeping.stop();
		_lookTimer.callEach(kLookEach);
		_blinkTimer.callEach(kBlinkEach);
	}
	show();
}

QRect EmptyChat::catRect() const {
	if (!WithCat()) {
		return QRect();
	}
	const auto size = S(kLogo);
	return QRect(
		(width() - size) / 2,
		cardRect().y() - HeadHeight(),
		size,
		size);
}

void EmptyChat::updateCat() {
	if (!WithCat()) {
		return;
	}
	const auto skip = S(24);
	update(catRect().marginsAdded({ skip, skip, 2 * skip, skip }));
}

void EmptyChat::look() {
	if (!WithCat()) {
		return;
	}
	const auto now = crl::now();
	const auto cursor = QCursor::pos();
	if (!window()->isActiveWindow() && !underMouse()) {
		// Not looking at the other programs, just falls asleep.
		_eyesTo = QPointF();
	} else if (_cursor != cursor) {
		_cursor = cursor;
		_cursorMoved = now;
		setAwake(true);
		if (_winked && !_winking.animating()) {
			_winked = false;
			_winking.start([=] { updateCat(); }, 1., 0., kFade);
		}
		const auto delta = QPointF(
			mapFromGlobal(cursor) - catRect().center());
		const auto length = std::hypot(delta.x(), delta.y());
		const auto power = std::min(length / S(160), 1.);
		_eyesTo = (length > 0.)
			? QPointF(
				delta.x() / length * power * 5.,
				delta.y() / length * power * 4.)
			: QPointF();
	}
	if (_awake && now - _cursorMoved > kSleepAfter) {
		_eyesTo = QPointF();
		setAwake(false);
	}
	if (_eyes != _eyesTo && !_moving.animating()) {
		_movingLast = now;
		_moving.start();
	}
}

void EmptyChat::setAwake(bool awake) {
	if (_awake == awake) {
		return;
	}
	_awake = awake;
	if (!awake && _winked) {
		_winked = false;
		_winking.start([=] { updateCat(); }, 1., 0., kFade);
	}
	_sleeping.start(
		[=] { updateCat(); },
		awake ? 1. : 0.,
		awake ? 0. : 1.,
		awake ? kFade : crl::time(600),
		anim::easeOutCubic);
	if (awake) {
		_dreaming.stop();
	} else {
		_dreaming.start([=] { updateCat(); }, 0., 1., kDreamFor);
	}
}

void EmptyChat::blink() {
	if (_awake && !_winked) {
		_blinking.start([=] { updateCat(); }, 0., 1., crl::time(170));
	}
}

void EmptyChat::wink() {
	_winked = true;
	_winking.start([=] { updateCat(); }, 0., 1., kFade, anim::easeOutCubic);
	base::call_delayed(crl::time(700), this, [=] {
		if (_winked) {
			_winked = false;
			_winking.start([=] { updateCat(); }, 1., 0., kFade);
		}
	});
}

void EmptyChat::hop() {
	_hopping.start([=] { updateCat(); }, 0., 1., crl::time(520));
}

void EmptyChat::greet() {
	if (isHidden() || !_revealed) {
		return;
	}
	_cursorMoved = crl::now();
	setAwake(true);
	hop();
}

void EmptyChat::paintCat(QPainter &p, QRect rect) {
	const auto sleep = _sleeping.value(_awake ? 0. : 1.);
	const auto wink = _winking.value(_winked ? 1. : 0.);
	const auto blinked = _blinking.animating()
		? std::sin(_blinking.value(1.) * kPi)
		: 0.;
	const auto hopped = _hopping.animating() ? _hopping.value(1.) : 1.;
	const auto jump = std::abs(std::sin(hopped * 2 * kPi)) * (1. - hopped);
	const auto was = p.opacity();

	p.save();
	p.translate(rect.topLeft());
	p.scale(rect.width() / 100., rect.height() / 100.);
	p.setPen(Qt::NoPen);
	p.setBrush(kCatBack);
	p.drawRoundedRect(QRectF(0, 0, 100, 100), 24, 24);
	auto clip = QPainterPath();
	clip.addRoundedRect(QRectF(0, 0, 100, 100), 24, 24);
	p.setClipPath(clip, Qt::IntersectClip);
	p.translate(
		_eyes.x() * .3,
		_eyes.y() * .3 - jump * 12. + sleep * 2.);

	static const auto head = CatHead();
	p.setBrush(kCatFur);
	p.drawPath(head);

	p.translate(_eyes.x() * .7, _eyes.y() * .7);
	const auto eye = [&](float64 left, float64 shown) {
		if (shown <= 0.) {
			return;
		}
		const auto height = std::max(16. * (1. - .9 * blinked), 1.6);
		p.setOpacity(was * shown);
		p.setPen(Qt::NoPen);
		p.setBrush(kCatBack);
		p.drawRoundedRect(
			QRectF(left, 51. - height / 2., 7., height),
			std::min(3.5, height / 2.),
			std::min(3.5, height / 2.));
	};
	const auto arc = [&](const QPainterPath &path, float64 shown) {
		if (shown <= 0.) {
			return;
		}
		p.setOpacity(was * shown);
		p.setBrush(Qt::NoBrush);
		p.setPen(QPen(kCatBack, 5.5, Qt::SolidLine, Qt::RoundCap));
		p.drawPath(path);
	};
	eye(33., 1. - sleep);
	eye(60., (1. - sleep) * (1. - wink));
	arc(Arc({ 56., 53. }, { 7.5, -8. }, 15.), wink * (1. - sleep));
	arc(Arc({ 30., 51. }, { 6.5, 6. }, 13.), sleep);
	arc(Arc({ 57., 51. }, { 6.5, 6. }, 13.), sleep);
	p.restore();

	if (sleep > 0. && _dreaming.animating()) {
		const auto time = _dreaming.value(1.) * 5.;
		p.save();
		p.setPen(st::windowSubTextFg);
		for (auto i = 0; i != 3; ++i) {
			const auto part = time - i / 3.;
			if (part < 0.) {
				continue;
			}
			const auto phase = part - std::floor(part);
			auto font = st::emptyChatRowFont->f;
			font.setPixelSize(S(9) + int(phase * S(6)));
			p.setFont(font);
			p.setOpacity(was * sleep * std::sin(phase * kPi) * .9);
			p.drawText(
				QPointF(
					rect.x() + rect.width() + phase * S(14),
					rect.y() + S(14) - phase * S(18)),
				u"z"_q);
		}
		p.restore();
	}
	p.setOpacity(was);
}

void EmptyChat::conceal() {
	_revealed = false;
	_lookTimer.cancel();
	_blinkTimer.cancel();
	_moving.stop();
	_dreaming.stop();
	_reveal.stop();
	setSelected(-1);
	setPressed(-1);
	hide();
}

void EmptyChat::finishReveal() {
	_reveal.stop();
}

QRect EmptyChat::cardRect() const {
	const auto cardWidth = std::min(S(kCardWidth), width() - 2 * S(24));
	const auto cardHeight = Rows() * S(kRowHeight) + 2 * S(kCardPadding);
	const auto top = (height() - HeadHeight() - cardHeight - S(20)) / 2;
	return QRect(
		(width() - cardWidth) / 2,
		std::max(top, S(16)) + HeadHeight(),
		cardWidth,
		cardHeight);
}

QRect EmptyChat::rowRect(int index) const {
	const auto padding = S(kCardPadding);
	const auto inner = cardRect().marginsRemoved(
		{ padding, padding, padding, padding });
	return QRect(
		inner.x(),
		inner.y() + index * S(kRowHeight),
		inner.width(),
		S(kRowHeight));
}

int EmptyChat::rowAt(QPoint position) const {
	for (auto i = 0; i != Rows(); ++i) {
		if (rowRect(i).contains(position)) {
			return i;
		}
	}
	return -1;
}

void EmptyChat::toggle(Ui::Animations::Simple &animation, bool shown) {
	animation.start(
		[=] { update(cardRect()); },
		shown ? 0. : 1.,
		shown ? 1. : 0.,
		kFade,
		anim::easeOutCubic);
}

void EmptyChat::setSelected(int index) {
	if (_selected == index) {
		return;
	}
	const auto was = std::exchange(_selected, index);
	if (was >= 0) {
		toggle(_rows[was].over, false);
	}
	if (index >= 0) {
		toggle(_rows[index].over, true);
	}
	setCursor((index >= 0) ? style::cur_pointer : style::cur_default);
}

void EmptyChat::setPressed(int index) {
	if (_pressed == index) {
		return;
	}
	const auto was = std::exchange(_pressed, index);
	if (was >= 0) {
		toggle(_rows[was].down, false);
	}
	if (index >= 0) {
		toggle(_rows[index].down, true);
	}
}

void EmptyChat::mouseMoveEvent(QMouseEvent *e) {
	setSelected(rowAt(e->pos()));
	if (_selected < 0) {
		setCursor(catRect().contains(e->pos())
			? style::cur_pointer
			: style::cur_default);
	}
}

void EmptyChat::mousePressEvent(QMouseEvent *e) {
	if (e->button() == Qt::LeftButton) {
		setSelected(rowAt(e->pos()));
		setPressed(_selected);
		_catPressed = catRect().contains(e->pos());
	}
}

void EmptyChat::mouseReleaseEvent(QMouseEvent *e) {
	const auto pressed = _pressed;
	setPressed(-1);
	if (std::exchange(_catPressed, false)
		&& catRect().contains(e->pos())) {
		_cursorMoved = crl::now();
		setAwake(true);
		wink();
		hop();
		return;
	}
	if (e->button() == Qt::LeftButton
		&& pressed >= 0
		&& pressed == rowAt(e->pos())) {
		// May open a chat and hide this widget, so nothing after it.
		Shortcuts::Launch(CommandFor(pressed));
	}
}

void EmptyChat::leaveEventHook(QEvent *e) {
	setSelected(-1);
}

void EmptyChat::validateBackground() {
	const auto ratio = style::DevicePixelRatio();
	if (_background.size() == size() * ratio) {
		return;
	}
	if (!Dark()) {
		_background = QImage(size() * ratio, QImage::Format_RGB32);
		_background.setDevicePixelRatio(ratio);
		_background.fill(st::windowBg->c);
		return;
	}
	_background = RenderGlow(
		size(),
		Themed(QColor(0x21, 0x1c, 0x33)),
		Themed(QColor(0x14, 0x12, 0x1b)),
		Themed(QColor(0x0e, 0x0d, 0x12)));
}

void EmptyChat::paintEvent(QPaintEvent *e) {
	if (size().isEmpty()) {
		return;
	}
	validateBackground();

	auto p = Painter(this);
	p.drawImage(0, 0, _background);

	const auto shown = _reveal.value(1.);
	const auto card = cardRect();
	auto hq = PainterHighQualityEnabler(p);

	// Head and card come in one after another.
	const auto part = [&](float64 from) {
		return std::clamp((shown - from) / (1. - from), 0., 1.);
	};
	const auto head = part(0.);
	const auto body = part(.25);

	p.save();
	p.setOpacity(head);
	p.translate(0, (1. - head) * S(kShift));
	auto top = card.y() - HeadHeight();
	if (WithCat()) {
		paintCat(p, catRect());
		top += S(kLogo) + S(kLogoSkip);
	}
	p.setFont(st::emptyChatTitleFont);
	p.setPen(st::windowFg);
	p.drawText(
		QRect(0, top, width(), S(kTitleHeight)),
		u"Pick a chat to start"_q,
		style::al_center);
	top += S(kTitleHeight) + S(kAboutTop);
	p.setFont(st::emptyChatAboutFont);
	p.setPen(st::windowSubTextFg);
	p.drawText(
		QRect(0, top, width(), S(kAboutHeight)),
		u"Or jump straight to one of these."_q,
		style::al_center);
	p.restore();

	p.save();
	p.setOpacity(body);
	p.translate(0, (1. - body) * S(kShift));
	const auto dark = Dark();
	const auto line = float64(st::lineWidth);
	p.setPen(QPen(dark ? Themed(QColor(0x28, 0x24, 0x33)) : st::shadowFg->c, line));
	p.setBrush(dark ? Themed(QColor(0x1a, 0x17, 0x22)) : st::windowBg->c);
	p.drawRoundedRect(
		QRectF(card).marginsRemoved(
			{ line / 2., line / 2., line / 2., line / 2. }),
		S(kCardRadius),
		S(kCardRadius));
	const auto overBg = dark ? Themed(QColor(0x25, 0x20, 0x33)) : st::windowBgOver->c;
	const auto downBg = dark
		? Themed(QColor(0x30, 0x29, 0x45))
		: st::windowBgRipple->c;
	for (auto i = 0; i != Rows(); ++i) {
		const auto row = rowRect(i);
		const auto over = _rows[i].over.value((_selected == i) ? 1. : 0.);
		const auto down = _rows[i].down.value((_pressed == i) ? 1. : 0.);
		if (over > 0. || down > 0.) {
			p.setOpacity(body * std::max(over, down));
			p.setPen(Qt::NoPen);
			p.setBrush(anim::color(overBg, downBg, down));
			p.drawRoundedRect(row, S(kRowRadius), S(kRowRadius));
			p.setOpacity(body);
		}
		const auto &icon = (i == 0)
			? st::emptyChatSearchIcon
			: (i == 1)
			? st::emptyChatContactsIcon
			: (i == 2)
			? st::emptyChatSavedIcon
			: st::menuIconShortcut;
		const auto left = row.x() + S(kRowPadding);
		icon.paint(
			p,
			left,
			row.y() + (row.height() - icon.height()) / 2,
			width(),
			st::windowActiveTextFg->c);
		const auto textLeft = left + icon.width() + S(kRowPadding);
		const auto text = (i == 0)
			? tr::lng_dlg_filter(tr::now)
			: (i == 1)
			? tr::lng_menu_contacts(tr::now)
			: (i == 2)
			? tr::lng_saved_messages(tr::now)
			: u"Quick jump"_q;
		const auto key = (i == 0)
			? u"Ctrl+F"_q
			: (i == 1)
			? u"Ctrl+J"_q
			: (i == 2)
			? u"Ctrl+0"_q
			: u"Ctrl+Space"_q;
		const auto textRect = QRect(
			textLeft,
			row.y(),
			row.x() + row.width() - S(kRowPadding) - textLeft,
			row.height());
		p.setFont(st::emptyChatRowFont);
		p.setPen(st::windowFg);
		p.drawText(textRect, text, style::al_left);
		p.setFont(st::emptyChatKeyFont);
		p.setPen(anim::pen(
			st::windowSubTextFg,
			st::windowActiveTextFg,
			over));
		p.drawText(textRect, key, style::al_right);
	}
	p.restore();
}

} // namespace Ayra
