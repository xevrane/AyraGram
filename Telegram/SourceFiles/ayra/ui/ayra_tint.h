// AyraGram: every chat colours the window with its own picture.
#pragma once

#include "ui/effects/animations.h"

namespace style {
class palette;
struct RoundCheckbox;
} // namespace style

namespace Ui {
class ChatTheme;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace Ayra {

// Fills the image with a soft light from the top, with a fine grain.
[[nodiscard]] QImage RenderGlow(
	QSize size,
	QColor top,
	QColor middle,
	QColor edge);

class Tint final {
public:
	Tint(
		not_null<Window::SessionController*> controller,
		Fn<void()> refreshStyle);
	~Tint();

	[[nodiscard]] static Tint *For(
		not_null<Window::SessionController*> controller);

	// Turns a color of our own purple theme to the color of the chat.
	[[nodiscard]] QColor apply(QColor color) const;

	void adjust(not_null<style::palette*> palette) const;
	[[nodiscard]] bool paintGlow(
		QPainter &p,
		not_null<Ui::ChatTheme*> theme,
		QSize size,
		QRect clip);

	[[nodiscard]] rpl::producer<> updates() const {
		return _updates.events();
	}

private:
	void setPeer(PeerData *peer);
	void refresh();
	void change(QPointF to);
	void tick();
	[[nodiscard]] QPointF current() const;

	const not_null<Window::SessionController*> _controller;
	const Fn<void()> _refreshStyle;

	PeerData *_peer = nullptr;
	QPointF _from;
	QPointF _to;
	Ui::Animations::Simple _progress;
	bool _started = false;

	QImage _glowFrom;
	QImage _glow;
	int _glowStrength = -1;

	rpl::event_stream<> _updates;
	rpl::lifetime _peerLifetime;
	rpl::lifetime _lifetime;

};

// Our own colors are purple, this turns one of them to the color of the
// chosen dark theme. Nothing changes in the usual purple theme.
[[nodiscard]] QColor Themed(QColor purple);

[[nodiscard]] QColor Accent(not_null<Window::SessionController*> controller);
[[nodiscard]] QColor SelectedRowBg();

// The same colors for places that don't know their window.
[[nodiscard]] QColor CurrentTint(QColor color);
[[nodiscard]] QColor CurrentAccent();
[[nodiscard]] const style::RoundCheckbox &SelectionCheck();

} // namespace Ayra
