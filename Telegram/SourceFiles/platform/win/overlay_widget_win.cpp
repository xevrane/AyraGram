/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "platform/platform_overlay_widget.h"

#include "base/invoke_queued.h"
#include "ui/widgets/rp_window.h"

#include <windows.h>
#include <dwmapi.h>

namespace Platform {
namespace {

constexpr auto kRevealAnyway = crl::time(900);
constexpr auto kWaitFrame = "ayra_wait_frame";

void SetCloaked(not_null<QWidget*> window, bool cloaked) {
	const auto flag = BOOL(cloaked ? TRUE : FALSE);
	DwmSetWindowAttribute(
		reinterpret_cast<HWND>(window->winId()),
		DWMWA_CLOAK,
		&flag,
		sizeof(flag));
}

} // namespace

WinOverlayWidgetHelper::WinOverlayWidgetHelper(
	not_null<Ui::RpWindow*> window,
	Fn<void(bool)> maximize)
: DefaultOverlayWidgetHelper(window, std::move(maximize))
, _window(window)
, _revealTimer([=] { reveal(); }) {
}

void WinOverlayWidgetHelper::beforeShow(bool fullscreen) {
	DefaultOverlayWidgetHelper::beforeShow(fullscreen);
	if (!_window->isHidden()) {
		return;
	}
	_waiting = true;
	_revealing = false;
	_window->setProperty(kWaitFrame, true);
	SetCloaked(_window, true);
	_revealTimer.callOnce(kRevealAnyway);
}

void WinOverlayWidgetHelper::framePainted() {
	if (!_waiting || _revealing || _window->isHidden()) {
		return;
	}
	_revealing = true;

	// The frame is sent to the screen right after this paint event.
	InvokeQueued(_window, [=] {
		InvokeQueued(_window, [=] {
			if (_revealing) {
				DwmFlush();
				reveal();
			}
		});
	});
}

void WinOverlayWidgetHelper::reveal() {
	_revealTimer.cancel();
	_revealing = false;
	if (!base::take(_waiting)) {
		return;
	}
	_window->setProperty(kWaitFrame, false);
	if (!_window->isHidden()) {
		SetCloaked(_window, false);
	}
}

} // namespace Platform
