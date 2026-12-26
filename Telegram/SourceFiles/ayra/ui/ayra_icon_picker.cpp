// This file is part of AyraGram Desktop.
#include "ayra/ui/ayra_icon_picker.h"

#include "ayra/ayra_features.h"
#include "ayra/ui/ayra_logo.h"
#include "core/application.h"
#include "main/main_domain.h"
#include "tray.h"
#include "ui/painter.h"
#include "window/main_window.h"
#include "styles/style_widgets.h"

#ifdef Q_OS_WIN
#include "ayra/utils/windows_utils.h"
#endif // Q_OS_WIN

namespace Ayra {
namespace {

constexpr auto kColumns = 3;
constexpr auto kIcon = 56;
constexpr auto kCellHeight = 104;
constexpr auto kSide = 14;
constexpr auto kFade = crl::time(150);

[[nodiscard]] int S(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] QString NameFor(const QString &id) {
	return (id == u"dark"_q)
		? u"Dark"_q
		: (id == u"light"_q)
		? u"Light"_q
		: (id == u"deep"_q)
		? u"Deep purple"_q
		: (id == u"outline"_q)
		? u"Outline"_q
		: (id == u"sleepy"_q)
		? u"Sleepy"_q
		: u"Classic"_q;
}

} // namespace

IconPicker::IconPicker(QWidget *parent) : RpWidget(parent) {
	setMouseTracking(true);
	for (const auto &id : Features::Icons()) {
		_icons.push_back({
			.id = id,
			.name = NameFor(id),
			.image = AyraAssets::logoPreview(id, S(kIcon)),
		});
	}
	Features::Get().icon.changes() | rpl::on_next([=] {
		update();
	}, lifetime());
}

int IconPicker::resizeGetHeight(int width) {
	const auto rows = (int(_icons.size()) + kColumns - 1) / kColumns;
	return rows * S(kCellHeight);
}

QRect IconPicker::cell(int index) const {
	const auto width = (this->width() - 2 * S(kSide)) / kColumns;
	return QRect(
		S(kSide) + (index % kColumns) * width,
		(index / kColumns) * S(kCellHeight),
		width,
		S(kCellHeight)).marginsRemoved({ S(4), S(2), S(4), S(2) });
}

int IconPicker::at(QPoint position) const {
	for (auto i = 0; i != int(_icons.size()); ++i) {
		if (cell(i).contains(position)) {
			return i;
		}
	}
	return -1;
}

void IconPicker::setSelected(int index) {
	if (_selected == index) {
		return;
	}
	const auto was = std::exchange(_selected, index);
	const auto toggle = [&](int index, bool shown) {
		if (index >= 0) {
			_icons[index].over.start(
				[=] { update(cell(index)); },
				shown ? 0. : 1.,
				shown ? 1. : 0.,
				kFade);
		}
	};
	toggle(was, false);
	toggle(index, true);
	setCursor((index >= 0) ? style::cur_pointer : style::cur_default);
}

void IconPicker::mouseMoveEvent(QMouseEvent *e) {
	setSelected(at(e->pos()));
}

void IconPicker::leaveEventHook(QEvent *e) {
	setSelected(-1);
}

void IconPicker::mousePressEvent(QMouseEvent *e) {
	const auto index = at(e->pos());
	if (e->button() != Qt::LeftButton || index < 0) {
		return;
	}
	auto &icon = Features::Get().icon;
	if (icon.current() != _icons[index].id) {
		Features::Set(icon, _icons[index].id);
		ApplyAppIcon();
	}
}

void IconPicker::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);
	const auto now = Features::Get().icon.current();
	for (auto i = 0; i != int(_icons.size()); ++i) {
		const auto &icon = _icons[i];
		const auto rect = cell(i);
		const auto chosen = (icon.id == now);
		const auto over = icon.over.value((_selected == i) ? 1. : 0.);
		if (chosen || over > 0.) {
			auto color = st::windowActiveTextFg->c;
			color.setAlphaF(chosen ? .16 : (.08 * over));
			p.setBrush(color);
			const auto line = S(2);
			p.setPen(chosen
				? QPen(st::windowActiveTextFg->c, line)
				: QPen(Qt::NoPen));
			const auto half = line / 2.;
			p.drawRoundedRect(
				QRectF(rect).marginsRemoved({ half, half, half, half }),
				S(14),
				S(14));
		}
		p.drawImage(
			QRect(
				rect.x() + (rect.width() - S(kIcon)) / 2,
				rect.y() + S(10),
				S(kIcon),
				S(kIcon)),
			icon.image);
		p.setFont(chosen ? st::semiboldFont : st::normalFont);
		p.setPen(chosen ? st::windowActiveTextFg : st::windowFg);
		p.drawText(
			QRect(
				rect.x(),
				rect.y() + S(10) + S(kIcon) + S(5),
				rect.width(),
				S(20)),
			icon.name,
			style::al_center);
	}
}

void ApplyAppIcon() {
	AyraAssets::reloadLogo();
#ifdef Q_OS_WIN
	AyraAssets::loadAppIco();
	reloadAppIconFromTaskBar();
#endif // Q_OS_WIN
	Window::OverrideApplicationIcon(AyraAssets::currentAppLogo());
	Core::App().refreshApplicationIcon();
	Core::App().tray().updateIconCounters();
	Core::App().domain().notifyUnreadBadgeChanged();
}

} // namespace Ayra
