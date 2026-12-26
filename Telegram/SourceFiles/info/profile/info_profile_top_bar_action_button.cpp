/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "info/profile/info_profile_top_bar_action_button.h"

#include "lottie/lottie_icon.h"
#include "ui/effects/animation_value.h"
#include "ui/effects/ripple_animation.h"
#include "ui/painter.h"
#include "ui/rect.h"

#include "styles/style_info.h"
#include "styles/style_layers.h"

namespace Info::Profile {
namespace {

constexpr auto kIconFadeStart = 0.4;
constexpr auto kIconFadeRange = 1.0 - kIconFadeStart;

// A label shrinks before it gets elided.
[[nodiscard]] style::font FittingFont(const QString &text, int width) {
	const auto &font = st::infoProfileTopBarActionButtonFont;
	if (font->width(text) <= width) {
		return font;
	}
	const auto min = st::infoProfileTopBarActionButtonMinFontSize;
	for (auto size = font->size() - 1; size > min; --size) {
		auto smaller = style::font(size, font->flags(), font->family());
		if (smaller->width(text) <= width) {
			return smaller;
		}
	}
	return style::font(min, font->flags(), font->family());
}

} // namespace

TopBarActionButton::TopBarActionButton(
	not_null<QWidget*> parent,
	const QString &text,
	const QString &lottieName)
: RippleButton(parent, st::universalRippleAnimation)
, _text(text) {
	setupLottie(lottieName);
}

TopBarActionButton::TopBarActionButton(
	not_null<QWidget*> parent,
	const QString &text,
	const style::icon &icon)
: RippleButton(parent, st::universalRippleAnimation)
, _text(text)
, _icon(&icon) {
}

TopBarActionButton::~TopBarActionButton() = default;

void TopBarActionButton::setupLottie(const QString &lottieName) {
	_lottie = std::make_unique<Lottie::Icon>(Lottie::IconDescriptor{
		.name = lottieName,
		.color = _lottieColor,
		.sizeOverride = Size(st::infoProfileTopBarActionButtonLottieSize),
	});
	_lottie->animate([=] { update(); }, 0, _lottie->framesCount() - 1);
}

void TopBarActionButton::convertToToggle(
		const style::icon &offIcon,
		const style::icon &onIcon,
		const QString &offLottie,
		const QString &onLottie) {
	_isToggle = true;
	_offIcon = &offIcon;
	_onIcon = &onIcon;
	_offLottie = offLottie;
	_onLottie = onLottie;
	_icon = _offIcon;
	_lottie.reset();
}

void TopBarActionButton::toggle(bool state) {
	if (!_isToggle || _toggleState == state) {
		return;
	}
	_toggleState = state;
	const auto &lottie = _toggleState ? _onLottie : _offLottie;
	setupLottie(lottie);
	_lottie->animate([=] {
		update();
		if (_lottie->frameIndex() == _lottie->framesCount() - 1) {
			_icon = _toggleState ? _onIcon : _offIcon;
			_lottie.reset();
		}
	}, 0, _lottie->framesCount() - 1);
}

void TopBarActionButton::finishAnimating() {
	if (_lottie) {
		_icon = _toggleState ? _onIcon : _offIcon;
		_lottie.reset();
		update();
	}
}

void TopBarActionButton::setText(const QString &text) {
	_text = text;
	update();
}

void TopBarActionButton::setLottieColor(const style::color *color) {
	_lottieColor = color;
	_lottie.reset();
	update();
}

void TopBarActionButton::setStyle(const TopBarActionButtonStyle &style) {
	_bgColor = style.bgColor;
	_fgColor = style.fgColor;
	_rippleColor = _fgColor
		? std::make_optional(
			anim::with_alpha(
				*_fgColor,
				st::infoProfileTopBarBackdropRippleOpacity))
		: std::nullopt;
	update();
}

void TopBarActionButton::setDragHover(bool hover) {
	if (_dragHover == hover) {
		return;
	}
	_dragHover = hover;
	_overAnimation.start(
		[=] { update(); },
		_dragHover ? 0. : 1.,
		_dragHover ? 1. : 0.,
		st::universalDuration);
}

void TopBarActionButton::setPrimary(bool primary) {
	_primary = primary;
	update();
}

QRect TopBarActionButton::circle() const {
	const auto full = std::min(style::ConvertScale(48), width());
	const auto progress = std::clamp(
		float64(height()) / st::infoProfileTopBarActionButtonSize,
		0.,
		1.);
	const auto size = int(base::SafeRound(full * progress));
	return QRect((width() - size) / 2, 0, size, size);
}

void TopBarActionButton::paintEvent(QPaintEvent *e) {
	auto p = Painter(this);

	const auto progress = std::clamp(
		float64(height()) / st::infoProfileTopBarActionButtonSize,
		0.,
		1.);
	if (progress <= 0.) {
		return;
	}
	const auto area = circle();
	const auto filled = _primary && !_fgColor;
	const auto icon = filled
		? st::windowFgActive->c
		: _fgColor.value_or(st::windowActiveTextFg->c);
	const auto name = _fgColor.value_or(st::windowSubTextFg->c);

	p.setOpacity(progress);
	{
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(filled
			? st::windowBgActive->c
			: _fgColor
			? _bgColor
			: st::windowBgOver->c);
		p.drawEllipse(area);

		const auto hovered = _overAnimation.value(
			(isOver() || _dragHover) ? 1. : 0.);
		if (hovered > 0.) {
			p.setOpacity(progress * hovered);
			p.setBrush(_rippleColor.value_or(anim::with_alpha(icon, 0.14)));
			p.drawEllipse(area);
			p.setOpacity(progress);
		}
		if (_dragHover) {
			const auto border = st::infoProfileTopBarActionButtonDragBorder;
			const auto half = border / 2.;
			p.setPen(QPen(icon, border));
			p.setBrush(Qt::NoBrush);
			p.drawEllipse(QRectF(area).marginsRemoved(
				{ half, half, half, half }));
		}
	}

	const auto ripple = _rippleColor.value_or(
		anim::with_alpha(icon, 0.16));
	paintRipple(p, area.x(), area.y(), &ripple);

	if (_lottie || _icon) {
		const auto iconSize = st::infoProfileTopBarActionButtonIconSize;
		const auto iconScale = (progress > kIconFadeStart)
			? (progress - kIconFadeStart) / kIconFadeRange
			: 0.0;
		p.setOpacity(iconScale);
		p.save();
		p.translate(QRectF(area).center());
		p.scale(iconScale, iconScale);
		p.translate(-iconSize / 2., -iconSize / 2.);
		if (_lottie) {
			_lottie->paint(p, 0, 0, icon);
		} else {
			_icon->paint(p, 0, 0, iconSize, icon);
		}
		p.restore();
		p.setOpacity(progress);
	}

	const auto textRect = QRect(
		0,
		area.height() + style::ConvertScale(5),
		width(),
		st::infoProfileTopBarActionButtonFont->height);
	const auto textScale = std::max(kIconFadeStart, progress);
	const auto textCenter = QPointF(
		textRect.x() + textRect.width() / 2.,
		textRect.y());
	p.translate(textCenter);
	p.scale(textScale, textScale);
	p.translate(-textCenter);

	const auto font = FittingFont(_text, width());
	p.setPen(name);
	p.setFont(font);
	p.drawText(
		textRect,
		font->elided(_text, width(), Qt::ElideMiddle),
		style::al_top);
}

void TopBarActionButton::onStateChanged(
		State was,
		StateChangeSource source) {
	RippleButton::onStateChanged(was, source);

	const auto over = isOver();
	if (over != ((was & StateFlag::Over) != 0)) {
		_overAnimation.start(
			[=] { update(); },
			over ? 0. : 1.,
			over ? 1. : 0.,
			st::universalDuration);
	}
}

QImage TopBarActionButton::prepareRippleMask() const {
	return Ui::RippleAnimation::EllipseMask(circle().size());
}

QPoint TopBarActionButton::prepareRippleStartPosition() const {
	return mapFromGlobal(QCursor::pos()) - circle().topLeft();
}

} // namespace Info::Profile
