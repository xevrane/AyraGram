// AyraGram: the look of the notification pop-ups.
#include "ayra/ui/ayra_notify.h"

#include "styles/style_window.h"

#include <cmath>

namespace Ayra {
namespace {

constexpr auto kShadowPower = 1.6;

struct Patch {
	int radius = 0;
	QRgb bg = 0;
	QRgb border = 0;
	QImage image;
	int corner = 0;
};

[[nodiscard]] QColor Mix(const QColor &a, const QColor &b, float64 part) {
	return QColor::fromRgbF(
		a.redF() + (b.redF() - a.redF()) * part,
		a.greenF() + (b.greenF() - a.greenF()) * part,
		a.blueF() + (b.blueF() - a.blueF()) * part);
}

// Distance from a point to the edge of a round rect, negative inside.
[[nodiscard]] float64 Distance(
		float64 x,
		float64 y,
		float64 from,
		float64 till,
		float64 radius) {
	const auto center = (from + till) / 2.;
	const auto half = (till - from) / 2. - radius;
	const auto dx = std::abs(x - center) - half;
	const auto dy = std::abs(y - center) - half;
	return std::hypot(std::max(dx, 0.), std::max(dy, 0.))
		+ std::min(std::max(dx, dy), 0.)
		- radius;
}

[[nodiscard]] Patch MakePatch(int radius, QColor bg, QColor border) {
	const auto ratio = style::DevicePixelRatio();
	const auto margin = NotifyShadow();
	const auto shift = style::ConvertScaleExact(2.);
	const auto extend = margin - shift;
	const auto line = float64(st::lineWidth);
	const auto strength = (bg.lightness() < 128) ? 0.46 : 0.17;

	auto result = Patch{ radius, bg.rgba(), border.rgba() };
	result.corner = margin + radius + 2;
	const auto side = 2 * result.corner + 2;
	result.image = QImage(
		QSize(side, side) * ratio,
		QImage::Format_ARGB32_Premultiplied);
	const auto from = float64(margin);
	const auto till = float64(side - margin);
	for (auto y = 0; y != side * ratio; ++y) {
		const auto row = reinterpret_cast<QRgb*>(result.image.scanLine(y));
		const auto py = (y + 0.5) / ratio;
		for (auto x = 0; x != side * ratio; ++x) {
			const auto px = (x + 0.5) / ratio;
			const auto edge = Distance(px, py, from, till, radius);
			const auto card = std::clamp(0.5 - edge * ratio, 0., 1.);
			const auto inner = std::clamp(
				0.5 - (edge + line) * ratio,
				0.,
				1.);
			const auto away = std::clamp(
				Distance(px, py - shift, from, till, radius) / extend,
				0.,
				1.);
			const auto shadow = strength
				* std::pow(1. - away, 1. + kShadowPower)
				* (1. - card);
			const auto ring = card - inner;
			const auto channel = [&](float64 a, float64 b) {
				return int(base::SafeRound((a * inner + b * ring) * 255.));
			};
			row[x] = qRgba(
				channel(bg.redF(), border.redF()),
				channel(bg.greenF(), border.greenF()),
				channel(bg.blueF(), border.blueF()),
				int(base::SafeRound((card + shadow) * 255.)));
		}
	}
	return result;
}

[[nodiscard]] const Patch &LookupPatch(int radius, QColor bg, QColor border) {
	static auto Cache = std::vector<Patch>();
	const auto i = ranges::find_if(Cache, [&](const Patch &patch) {
		return patch.radius == radius
			&& patch.bg == bg.rgba()
			&& patch.border == border.rgba();
	});
	if (i != end(Cache)) {
		return *i;
	} else if (Cache.size() > 3) {
		Cache.clear();
	}
	Cache.push_back(MakePatch(radius, bg, border));
	return Cache.back();
}

} // namespace

NotifyColors NotifyPalette() {
	const auto bg = st::notificationBg->c;
	const auto fg = st::windowFg->c;
	const auto dark = (bg.lightness() < 128);
	const auto accent = dark
		? st::windowActiveTextFg->c
		: st::windowBgActive->c;
	auto result = NotifyColors();
	result.bg = Mix(bg, accent, dark ? 0.04 : 0.);
	result.border = Mix(result.bg, accent, dark ? 0.17 : 0.2);
	result.name = st::dialogsNameFg->c;
	result.text = Mix(st::windowSubTextFg->c, fg, dark ? 0.24 : 0.42);
	result.accent = accent;
	result.accentOver = Mix(accent, dark ? fg : QColor(0, 0, 0), 0.12);
	result.onAccent = (accent.lightness() > 170)
		? QColor(18, 15, 28)
		: QColor(255, 255, 255);
	result.soft = Mix(result.bg, accent, dark ? 0.13 : 0.12);
	result.softOver = Mix(result.bg, accent, dark ? 0.22 : 0.2);
	result.field = Mix(bg, dark ? QColor(0, 0, 0) : accent, dark ? 0.2 : 0.06);
	return result;
}

int NotifyShadow() {
	return st::notifyShadow;
}

void PaintNotifyCard(QPainter &p, QRect card, int radius) {
	const auto colors = NotifyPalette();
	const auto &patch = LookupPatch(radius, colors.bg, colors.border);
	const auto ratio = style::DevicePixelRatio();
	const auto margin = NotifyShadow();
	const auto outer = card.marginsAdded({ margin, margin, margin, margin });
	const auto c = patch.corner;
	const auto side = patch.image.width() / ratio;
	const int xs[] = { 0, c, outer.width() - c, outer.width() };
	const int ys[] = { 0, c, outer.height() - c, outer.height() };
	const int from[] = { 0, c, side - c, side };
	const auto smooth = p.renderHints() & QPainter::SmoothPixmapTransform;
	p.setRenderHint(QPainter::SmoothPixmapTransform, false);
	for (auto j = 0; j != 3; ++j) {
		for (auto i = 0; i != 3; ++i) {
			const auto to = QRect(
				outer.x() + xs[i],
				outer.y() + ys[j],
				xs[i + 1] - xs[i],
				ys[j + 1] - ys[j]);
			if (to.isEmpty()) {
				continue;
			} else if (i == 1 && j == 1) {
				p.fillRect(to, colors.bg);
				continue;
			}
			p.drawImage(to, patch.image, QRect(
				QPoint(from[i], from[j]) * ratio,
				QSize(from[i + 1] - from[i], from[j + 1] - from[j]) * ratio));
		}
	}
	if (smooth) {
		p.setRenderHint(QPainter::SmoothPixmapTransform);
	}
}

} // namespace Ayra
