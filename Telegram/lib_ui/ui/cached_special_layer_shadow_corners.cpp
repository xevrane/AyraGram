// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/cached_special_layer_shadow_corners.h"

#include "ui/widgets/shadow.h"
#include "ui/rp_widget.h"
#include "ui/ui_utility.h"
#include "styles/style_layers.h"
#include "styles/style_widgets.h"

namespace Ui {

void PaintLayerShadow(QPainter &p, QRect box, RectParts sides) {
	static const auto shadow = BoxShadow(st::boxLayerShadow);

	// The sides that touch the window have no round corners.
	const auto skip = 2 * st::boxRadius;
	if (!(sides & RectPart::Top)) {
		box.setTop(box.top() - skip);
	}
	if (!(sides & RectPart::Bottom)) {
		box.setBottom(box.bottom() + skip);
	}
	shadow.paint(p, box, st::boxRadius);
}

QPixmap GrabWithLayerShadow(not_null<RpWidget*> target, RectParts sides) {
	SendPendingMoveResizeEvents(target);
	const auto &extend = st::boxRoundShadow.extend;
	const auto left = extend.left();
	const auto top = (sides & RectPart::Top) ? extend.top() : 0;
	const auto bottom = (sides & RectPart::Bottom) ? extend.bottom() : 0;
	const auto full = QSize(
		left + target->width() + extend.right(),
		top + target->height() + bottom);
	const auto ratio = style::DevicePixelRatio();
	auto result = QPixmap(full * ratio);
	result.setDevicePixelRatio(ratio);
	result.fill(Qt::transparent);
	{
		auto p = QPainter(&result);
		PaintLayerShadow(p, QRect(QPoint(left, top), target->size()), sides);
		RenderWidget(p, target, QPoint(left, top));
	}
	return result;
}

} // namespace Ui
