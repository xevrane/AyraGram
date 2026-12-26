// This file is part of AyraGram for Desktop.
// A wheel notch moves the content smoothly instead of a jump.
#pragma once

#include "ui/effects/animation_value.h"
#include "ui/effects/animations.h"

#include <QtGui/QWheelEvent>

namespace Ui {

class ScrollGlide final {
public:
	// Receives pixels and if the mouse position should be checked again,
	// returns false if there is nowhere to move. May destroy the glide.
	explicit ScrollGlide(Fn<bool(int, bool)> move)
	: _move(std::move(move))
	, _animation([=](crl::time now) { return step(now); }) {
	}

	// Precise touchpads and wheels are already smooth.
	[[nodiscard]] static bool Suits(not_null<QWheelEvent*> e) {
		const auto angle = e->angleDelta();
		return (e->phase() == Qt::NoScrollPhase)
			&& !anim::Disabled()
			&& angle.y()
			&& !angle.x()
			&& !(angle.y() % 120);
	}

	void add(int delta) {
		if (!active()) {
			_left = _carry = 0.;
			_last = _checked = crl::now() - kFirstStep;
		} else if ((_left < 0.) != (delta < 0)) {
			// Turned back, don't finish the old direction.
			_left = _carry = 0.;
		}
		_left += delta;
		if (!active()) {
			_animation.start();
		}
	}
	void stop() {
		_animation.stop();
	}
	[[nodiscard]] bool active() const {
		return _animation.animating();
	}

private:
	static constexpr auto kFirstStep = crl::time(6);
	static constexpr auto kLongestStep = crl::time(50);
	static constexpr auto kCheckMouseEach = crl::time(60);
	static constexpr auto kSoftness = 45.;

	bool step(crl::time now) {
		const auto passed = std::min(now - _last, kLongestStep);
		if (passed <= 0) {
			return true;
		}
		_last = now;
		const auto part = _left * (1. - std::exp(-passed / kSoftness));
		_left -= part;
		_carry += part;
		const auto finish = (std::abs(_left) < 0.5);
		const auto pixels = finish
			? int(std::round(_carry + _left))
			: int(_carry);
		if (!pixels) {
			return !finish;
		}
		_carry -= pixels;
		const auto check = finish || (now - _checked >= kCheckMouseEach);
		if (check) {
			_checked = now;
		}
		// Don't use any fields after this call.
		return _move(pixels, check) && !finish;
	}

	Fn<bool(int, bool)> _move;
	Ui::Animations::Basic _animation;
	float64 _left = 0.;
	float64 _carry = 0.;
	crl::time _last = 0;
	crl::time _checked = 0;

};

} // namespace Ui
