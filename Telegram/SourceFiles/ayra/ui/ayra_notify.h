// AyraGram: the look of the notification pop-ups.
#pragma once

namespace Ayra {

struct NotifyColors {
	QColor bg;
	QColor border;
	QColor name;
	QColor text;
	QColor accent;
	QColor accentOver;
	QColor onAccent;
	QColor soft;
	QColor softOver;
	QColor field;
};
[[nodiscard]] NotifyColors NotifyPalette();

// Free space for the soft shadow, on every side of the card.
[[nodiscard]] int NotifyShadow();

// Paints a round card together with its shadow.
void PaintNotifyCard(QPainter &p, QRect card, int radius);

} // namespace Ayra
