// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "ui/rect_part.h"

namespace Ui {

class RpWidget;

// AyraGram: the shadow of boxes and layers, it follows their round corners.
void PaintLayerShadow(
	QPainter &p,
	QRect box,
	RectParts sides = RectPart::AllSides);
[[nodiscard]] QPixmap GrabWithLayerShadow(
	not_null<RpWidget*> target,
	RectParts sides = RectPart::AllSides);

} // namespace Ui
