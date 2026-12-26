// AyraGram: the floating message box, shared by chats and topics.
#include "ayra/ui/ayra_compose_box.h"

#include "ayra/ui/ayra_tint.h"
#include "ui/painter.h"
#include "window/themes/window_theme.h"
#include "styles/style_chat_helpers.h"

#include <QtGui/QPainterPath>
#include <QtWidgets/QWidget>

namespace Ayra {
namespace {

constexpr auto kRadius = 16;

} // namespace

int BoxSide() {
	return style::ConvertScale(14);
}

int BoxTop() {
	return style::ConvertScale(6);
}

int BoxBottom() {
	return style::ConvertScale(14);
}

int BoxGap() {
	return style::ConvertScale(8);
}

void PaintBox(QPainter &p, QRect rect) {
	auto hq = PainterHighQualityEnabler(p);
	const auto line = float64(st::lineWidth);
	const auto half = line / 2.;
	const auto radius = style::ConvertScale(kRadius);
	p.setPen(QPen(
		(Window::Theme::IsNightMode()
			? Themed(QColor(0x28, 0x24, 0x33))
			: st::shadowFg->c),
		line));
	p.setBrush(st::historyReplyBg);
	p.drawRoundedRect(
		QRectF(rect).marginsRemoved({ half, half, half, half }),
		radius,
		radius);
}

void SetBoxGeometry(not_null<QWidget*> widget, QRect geometry) {
	if (widget->geometry() == geometry && !widget->mask().isEmpty()) {
		return;
	}
	widget->setGeometry(geometry);
	if (geometry.isEmpty()) {
		return;
	}
	const auto radius = style::ConvertScale(kRadius);
	auto path = QPainterPath();
	path.addRoundedRect(
		QRectF(QPointF(), QSizeF(geometry.size())),
		radius,
		radius);
	widget->setMask(QRegion(path.toFillPolygon().toPolygon()));
}

} // namespace Ayra
