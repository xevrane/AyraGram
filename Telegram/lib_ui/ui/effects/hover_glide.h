// This file is part of AyraGram for Desktop.
// One highlight that follows the mouse from place to place.
#pragma once

#include "ui/effects/animation_value.h"
#include "ui/effects/animations.h"
#include "ui/painter.h"

#include <QtGui/QPainter>

namespace Ui {

class HoverGlide final {
public:
	explicit HoverGlide(Fn<void(QRect)> repaint)
	: _repaint(std::move(repaint)) {
	}

	// Safe to call on every paint, only a change starts an animation.
	void show(uint64 key, QRectF rect, bool glide = true) {
		if (_shown && _key == key) {
			if (_rect != rect) {
				// The place itself has moved, stay on it.
				_from.translate(rect.topLeft() - _rect.topLeft());
				_rect = rect;
				_last = _last.united(outer(current()));
			}
			return;
		}
		const auto visible = opacity();
		const auto was = current();
		const auto distance = was.center() - rect.center();
		const auto distant = std::hypot(distance.x(), distance.y())
			> kFar * std::max(rect.height(), was.height());
		const auto moves = glide && !distant && (visible > 0.1);
		_key = key;
		_rect = rect;
		_from = moves ? was : rect;
		_last = _last.united(outer(was)).united(outer(rect));
		_move.stop();
		if (moves) {
			_move.start([=] { step(); }, 0., 1., kMove, anim::easeOutCubic);
		}
		_shown = true;
		fade((moves || !visible) ? visible : 0., 1., kFadeIn);
	}

	void hide(uint64 key) {
		if (_key == key) {
			hide();
		}
	}

	void hide() {
		if (_shown) {
			const auto visible = opacity();
			_shown = false;
			fade(visible, 0., kFadeOut);
		}
	}

	[[nodiscard]] uint64 key() const {
		return _shown ? _key : 0;
	}
	[[nodiscard]] QRectF target() const {
		return _shown ? _rect : QRectF();
	}
	[[nodiscard]] float64 opacity() const {
		return std::clamp(_opacity.value(_shown ? 1. : 0.), 0., 1.);
	}
	[[nodiscard]] QRectF current() const {
		const auto progress = _move.value(1.);
		const auto mix = [&](float64 a, float64 b) {
			return a + (b - a) * progress;
		};
		return QRectF(
			mix(_from.x(), _rect.x()),
			mix(_from.y(), _rect.y()),
			mix(_from.width(), _rect.width()),
			mix(_from.height(), _rect.height()));
	}
	[[nodiscard]] bool touches(QRectF rect) const {
		return (opacity() > 0.) && current().intersects(rect);
	}

	void paint(
			QPainter &p,
			QPointF shift,
			const QColor &color,
			float64 radius) const {
		Paint(p, current().translated(shift), color, radius, opacity());
	}

	// The theme's hover colour is barely visible, take it further.
	[[nodiscard]] static QColor Clear(const QColor &over, const QColor &bg) {
		if (over.alpha() < 255 || bg.alpha() < 255) {
			return over;
		}
		const auto part = [](int over, int bg) {
			return std::clamp(int(bg + (over - bg) * kContrast), 0, 255);
		};
		return QColor(
			part(over.red(), bg.red()),
			part(over.green(), bg.green()),
			part(over.blue(), bg.blue()));
	}

	static void Paint(
			QPainter &p,
			QRectF rect,
			const QColor &color,
			float64 radius,
			float64 opacity) {
		if (opacity <= 0. || rect.isEmpty()) {
			return;
		}
		auto hq = PainterHighQualityEnabler(p);
		const auto was = p.opacity();
		p.setOpacity(was * opacity);
		p.setPen(Qt::NoPen);
		p.setBrush(color);
		p.drawRoundedRect(rect, radius, radius);
		p.setOpacity(was);
	}

private:
	static constexpr auto kMove = crl::time(170);
	static constexpr auto kFadeIn = crl::time(110);
	static constexpr auto kFadeOut = crl::time(220);
	static constexpr auto kFar = 6.;
	static constexpr auto kContrast = 1.9;

	[[nodiscard]] static QRect outer(QRectF rect) {
		return rect.isEmpty()
			? QRect()
			: rect.toAlignedRect().marginsAdded({ 1, 1, 1, 1 });
	}

	void fade(float64 from, float64 to, crl::time duration) {
		_opacity.stop();
		if (from != to) {
			_opacity.start([=] { step(); }, from, to, duration);
		}
	}

	// Only the place where it was and where it is now.
	void step() {
		const auto now = outer(current());
		const auto dirty = _last.united(now);
		_last = now;
		_repaint(dirty);
	}

	const Fn<void(QRect)> _repaint;
	QRectF _rect;
	QRectF _from;
	QRect _last;
	uint64 _key = 0;
	bool _shown = false;
	Ui::Animations::Simple _move;
	Ui::Animations::Simple _opacity;

};

} // namespace Ui
