// AyraGram: the place where a dragged chat can be dropped to open on the side.
#include "ayra/ui/ayra_side_drop.h"

#include "ui/painter.h"
#include "styles/palette.h"
#include "styles/style_widgets.h"

#include <QtCore/QMimeData>
#include <QtGui/QDragEnterEvent>

namespace Ayra {
namespace {

[[nodiscard]] int S(int value) {
	return style::ConvertScale(value);
}

} // namespace

SideDrop::SideDrop(QWidget *parent) : RpWidget(parent) {
	setAcceptDrops(true);
}

void SideDrop::setOver(bool over) {
	if (_over != over) {
		_over = over;
		_overAnimation.start(
			[=] { update(); },
			over ? 0. : 1.,
			over ? 1. : 0.,
			crl::time(160),
			anim::easeOutCubic);
	}
}

void SideDrop::dragEnterEvent(QDragEnterEvent *e) {
	if (e->mimeData()->hasFormat(u"application/x-telegram-dialog"_q)) {
		setOver(true);
		e->setDropAction(Qt::CopyAction);
		e->accept();
	}
}

void SideDrop::dragLeaveEvent(QDragLeaveEvent *e) {
	setOver(false);
}

void SideDrop::dropEvent(QDropEvent *e) {
	_dropped = true;
	e->setDropAction(Qt::CopyAction);
	e->accept();
}

void SideDrop::paintEvent(QPaintEvent *e) {
	const auto over = _overAnimation.value(_over ? 1. : 0.);
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);
	const auto area = QRectF(rect()).marginsRemoved(
		QMarginsF(S(14), S(14), S(14), S(14)));
	const auto accent = st::windowActiveTextFg->c;
	auto bg = st::windowBg->c;
	bg.setAlphaF(0.82 + 0.1 * over);
	auto pen = QPen(accent, S(2));
	pen.setDashPattern({ 5., 4. });
	p.setPen(pen);
	p.setBrush(bg);
	p.drawRoundedRect(area, S(18), S(18));
	auto tint = accent;
	tint.setAlphaF(0.06 + 0.14 * over);
	p.setPen(Qt::NoPen);
	p.setBrush(tint);
	p.drawRoundedRect(area, S(18), S(18));
	p.setPen(accent);
	p.setFont(st::semiboldFont);
	p.drawText(area, u"Drop here to open on the side"_q, style::al_center);
}

} // namespace Ayra
