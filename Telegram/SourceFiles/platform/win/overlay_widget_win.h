/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/timer.h"

namespace Platform {

// AyraGram: the window stays invisible till its first frame is painted,
// otherwise it is white while the video card prepares everything.
class WinOverlayWidgetHelper final : public DefaultOverlayWidgetHelper {
public:
	WinOverlayWidgetHelper(
		not_null<Ui::RpWindow*> window,
		Fn<void(bool)> maximize);

	void beforeShow(bool fullscreen) override;
	void framePainted() override;

private:
	void reveal();

	const not_null<Ui::RpWindow*> _window;
	base::Timer _revealTimer;
	bool _waiting = false;
	bool _revealing = false;

};

inline std::unique_ptr<OverlayWidgetHelper> CreateOverlayWidgetHelper(
		not_null<Ui::RpWindow*> window,
		Fn<void(bool)> maximize) {
	return std::make_unique<WinOverlayWidgetHelper>(
		window,
		std::move(maximize));
}

} // namespace Platform
