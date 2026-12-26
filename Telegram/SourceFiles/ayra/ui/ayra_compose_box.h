// AyraGram: the floating message box, shared by chats and topics.
#pragma once

namespace Ayra {

[[nodiscard]] int BoxSide();
[[nodiscard]] int BoxTop();
[[nodiscard]] int BoxBottom();
[[nodiscard]] int BoxGap();

void PaintBox(QPainter &p, QRect rect);

// Cuts the corners of a plain full width button.
void SetBoxGeometry(not_null<QWidget*> widget, QRect geometry);

} // namespace Ayra
