// AyraGram: the look of the call screen.
#include "ayra/ui/ayra_call.h"

#include "ayra/ayra_features.h"
#include "ayra/ui/ayra_tint.h"
#include "data/data_changes.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/image/image_prepare.h"
#include "ui/painter.h"
#include "webrtc/webrtc_voice_peak.h"
#include "window/themes/window_theme.h"

#include "styles/style_basic.h"
#include "styles/style_calls.h"

#include <QtSvg/QSvgRenderer>
#include <cmath>

namespace Ayra {
namespace {

constexpr auto kDriftSeconds = 16.;
constexpr auto kCatPoints = 360;
constexpr auto kBaseWidth = 192;
constexpr auto kBaseHeight = 134;
constexpr auto kBaseScale = 3;

[[nodiscard]] float64 S(float64 value) {
	return style::ConvertScaleExact(value);
}

[[nodiscard]] int I(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] QColor Alpha(QColor color, float64 alpha) {
	color.setAlphaF(color.alphaF() * std::clamp(alpha, 0., 1.));
	return color;
}

[[nodiscard]] QColor Lighter(const QColor &color, float64 part) {
	return anim::color(color, QColor(255, 255, 255, color.alpha()), part);
}

[[nodiscard]] QByteArray IconBody(CallIcon icon) {
	switch (icon) {
	case CallIcon::Microphone: return R"(<rect x="9" y="3" width="6" height="11" rx="3"/><path d="M5.5 11.5a6.5 6.5 0 0 0 13 0M12 18v3"/>)";
	case CallIcon::MicrophoneOff: return R"(<path d="M9 9.500V6a3 3 0 0 1 6 0v5M14 13.300a3 3 0 0 1 -5 -2.200M5.500 11.500a6.500 6.500 0 0 0 11 4.700M18.500 11.500v.6M12 18v3M4 4l16 16"/>)";
	case CallIcon::Camera: return R"(<rect x="3" y="6.500" width="12.500" height="11" rx="3"/><path d="M15.500 11l5 -3v8l-5 -3"/>)";
	case CallIcon::Screen: return R"(<rect x="3" y="4.500" width="18" height="12.500" rx="2.500"/><path d="M9 20.500h6M12 13.500V8M9.500 10.200L12 7.800l2.500 2.400"/>)";
	case CallIcon::AddPeople: return R"(<circle cx="10" cy="8" r="3.700"/><path d="M3.500 19.500c.5 -3.500 3 -5.500 6.500 -5.500c1.300 0 2.500 .3 3.500 .8M18 14v6M15 17h6"/>)";
	case CallIcon::Phone: return R"(<path d="M5.200 4h3l1.600 4l-2 1.600a12 12 0 0 0 6.600 6.600l1.600 -2l4 1.600v3a1.700 1.700 0 0 1 -1.800 1.700A16 16 0 0 1 3.500 5.800A1.700 1.700 0 0 1 5.200 4z"/>)";
	case CallIcon::HangUp: return R"(<path d="M3.200 14.600c-.5 -1.900 .4 -3.600 2 -4.500a14 14 0 0 1 13.600 0c1.600 .9 2.500 2.600 2 4.500l-.3 1a1.200 1.200 0 0 1 -1.500 .8l-3 -1a1.200 1.200 0 0 1 -.8 -1.200v-1.700a11 11 0 0 0 -6.400 0v1.700a1.200 1.200 0 0 1 -.8 1.200l-3 1a1.200 1.200 0 0 1 -1.500 -.8z"/>)";
	case CallIcon::Close: return R"(<path d="M6 6l12 12M18 6L6 18"/>)";
	case CallIcon::Lock: return R"(<rect x="5" y="10.500" width="14" height="10" rx="3"/><path d="M8.500 10.500V7.500a3.500 3.500 0 0 1 7 0v3"/>)";
	case CallIcon::Left: return R"(<path d="M14 6l-6 6l6 6"/>)";
	case CallIcon::Right: return R"(<path d="M10 6l6 6l-6 6"/>)";
	case CallIcon::Up: return R"(<path d="M6 15l6 -6l6 6"/>)";
	case CallIcon::People: return R"(<circle cx="9.500" cy="8" r="3.600"/><path d="M3 19.500c.5 -3.600 3 -5.600 6.500 -5.600s6 2 6.500 5.600M15.500 4.700a3.600 3.600 0 0 1 0 6.600M18 14.400c1.700 .8 2.700 2.500 3 5.100"/>)";
	case CallIcon::More: return R"(<path d="M6 12h.01M12 12h.01M18 12h.01" stroke-width="2.800"/>)";
	case CallIcon::Message: return R"(<path d="M6.500 4.500h11a3 3 0 0 1 3 3v6a3 3 0 0 1 -3 3h-5l-4 3.500v-3.500h-2a3 3 0 0 1 -3 -3v-6a3 3 0 0 1 3 -3z"/>)";
	case CallIcon::Hand: return R"(<path d="M8 12.500V6a1.400 1.400 0 0 1 2.800 0v5M10.800 11V4.400a1.400 1.400 0 0 1 2.800 0V11M13.600 11V5.600a1.400 1.400 0 0 1 2.800 0V12M16.400 9.200a1.400 1.400 0 0 1 2.800 0V14.500c0 4 -2.400 6.500 -6 6.500c-3 0 -4.600 -1.300 -6 -3.800l-2.300 -4.100a1.400 1.400 0 0 1 2.400 -1.400L8 13.300"/>)";
	case CallIcon::Bell: return R"(<path d="M6 16.500V11a6 6 0 0 1 12 0v5.500l1.500 1.500h-15zM10 20.500a2.200 2.200 0 0 0 4 0"/>)";
	case CallIcon::Settings: return R"(<path d="M4 7.500h9M18 7.500h2M4 16.500h2M11 16.500h9"/><circle cx="15.500" cy="7.500" r="2.500"/><circle cx="8.500" cy="16.500" r="2.500"/>)";
	}
	Unexpected("Icon in Ayra::IconBody.");
}

[[nodiscard]] const QImage &IconImage(
		CallIcon icon,
		int size,
		const QColor &color) {
	struct Entry {
		CallIcon icon = CallIcon();
		int size = 0;
		QRgb color = 0;
		QImage image;
	};
	static auto Cache = std::vector<Entry>();
	const auto i = ranges::find_if(Cache, [&](const Entry &entry) {
		return entry.icon == icon
			&& entry.size == size
			&& entry.color == color.rgba();
	});
	if (i != end(Cache)) {
		return i->image;
	} else if (Cache.size() > 48) {
		Cache.clear();
	}
	const auto ratio = style::DevicePixelRatio();
	auto image = QImage(
		QSize(size, size) * ratio,
		QImage::Format_ARGB32_Premultiplied);
	image.fill(Qt::transparent);
	auto svg = QSvgRenderer(QByteArray()
		+ R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke=")"
		+ color.name(QColor::HexRgb).toLatin1()
		+ R"(" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">)"
		+ IconBody(icon)
		+ "</svg>");
	{
		auto p = QPainter(&image);
		auto hq = PainterHighQualityEnabler(p);
		p.setOpacity(color.alphaF());
		svg.render(&p, QRectF(QPointF(), QSizeF(image.size())));
	}
	image.setDevicePixelRatio(ratio);
	Cache.push_back({ icon, size, color.rgba(), std::move(image) });
	return Cache.back().image;
}

[[nodiscard]] QPolygonF CatShape(
		QPointF center,
		float64 radius,
		float64 wobble,
		float64 seconds,
		float64 seed) {
	struct Point {
		float64 angle = 0.;
		float64 cos = 0.;
		float64 sin = 0.;
		float64 ear = 0.;
	};
	static const auto Points = [] {
		auto result = std::vector<Point>();
		for (auto i = 0; i != kCatPoints; ++i) {
			const auto angle = i * 2. * M_PI / kCatPoints;
			auto ear = 0.;
			for (const auto at : { -2.2, -0.94 }) {
				const auto away = std::abs(std::atan2(
					std::sin(angle - at),
					std::cos(angle - at))) / 0.36;
				const auto soft = std::hypot(away, 0.15);
				if (soft < 1.) {
					ear = std::max(ear, 0.47 * std::pow(1. - soft, 1.12));
				}
			}
			result.push_back({ angle, std::cos(angle), std::sin(angle), ear });
		}
		return result;
	}();
	auto result = QPolygonF();
	result.reserve(kCatPoints);
	for (const auto &point : Points) {
		const auto a = point.angle;
		const auto wave = std::sin(a * 3 + seconds * 1.3 + seed) * 0.5
			+ std::sin(a * 5 - seconds * 1.9 + seed * 2) * 0.3
			+ std::sin(a * 2 + seconds * 0.7) * 0.4;
		const auto r = radius * (1. + point.ear + wave * wobble);
		result.push_back(center + QPointF(point.cos * r * 1.05, point.sin * r));
	}
	return result;
}

[[nodiscard]] const style::font &NameFont() {
	static const auto result = style::font(
		I(15),
		style::FontFlag::Bold,
		0);
	return result;
}

} // namespace

CallLook CallLookFor(bool overVideo) {
	const auto light = !overVideo && !Window::Theme::IsNightMode();
	return light ? CallLook{
		.light = true,
		.text = QColor(28, 20, 48),
		.sub = QColor(77, 67, 102),
		.accent = QColor(111, 80, 214),
		.onAccent = QColor(255, 255, 255),
		.glass = QColor(255, 255, 255, 184),
		.line = QColor(255, 255, 255, 230),
		.hover = QColor(111, 80, 214, 36),
		.red = QColor(217, 52, 63),
	} : CallLook{
		.light = false,
		.text = QColor(255, 255, 255),
		.sub = QColor(255, 255, 255, 200),
		.accent = Themed(QColor(181, 159, 252)),
		.onAccent = Themed(QColor(18, 15, 28)),
		.glass = Themed(QColor(20, 14, 36, 164)),
		.line = QColor(255, 255, 255, 33),
		.hover = QColor(255, 255, 255, 36),
		.red = QColor(238, 75, 85),
	};
}

void PaintCallIcon(
		QPainter &p,
		CallIcon icon,
		QPointF center,
		int size,
		const QColor &color) {
	const auto half = size / 2.;
	p.drawImage(center - QPointF(half, half), IconImage(icon, size, color));
}

void PaintCallGlass(
		QPainter &p,
		QRectF rect,
		float64 radius,
		const CallLook &look) {
	auto hq = PainterHighQualityEnabler(p);
	const auto line = float64(st::lineWidth);
	const auto half = line / 2.;
	p.setPen(QPen(look.line, line));
	p.setBrush(look.glass);
	p.drawRoundedRect(
		rect.marginsRemoved({ half, half, half, half }),
		radius - half,
		radius - half);
}

CallVoices CallVoicesNow() {
	static auto Result = CallVoices();
	static auto Last = crl::time();
	const auto now = crl::now();
	const auto passed = now - Last;
	if (passed < 8) {
		return Result;
	}
	Last = now;
	const auto apply = [&](float64 &value, float64 peak) {
		const auto to = (peak < 0.015)
			? 0.
			: std::min(std::pow(peak * 1.5, 0.7), 1.);
		const auto time = (to > value) ? 50. : 170.;
		value += (to - value) * (1. - std::exp(-passed / time));
		if (value < 0.002) {
			value = 0.;
		}
	};
	apply(Result.remote, Webrtc::SpeakersPeak.take());
	apply(Result.mine, Webrtc::MicrophonePeak.take());
	return Result;
}

void PaintCallCat(
		QPainter &p,
		QPointF center,
		float64 radius,
		float64 seconds,
		float64 level,
		bool calling,
		const CallLook &look) {
	auto hq = PainterHighQualityEnabler(p);
	const auto glow = look.light ? look.accent : Themed(QColor(201, 184, 255));
	if (calling) {
		constexpr auto kWaves = 4;
		p.setBrush(Qt::NoBrush);
		for (auto i = 0; i != kWaves; ++i) {
			const auto full = seconds * 0.34 + i / float64(kWaves);
			const auto part = full - std::floor(full);
			const auto opacity = 0.75 * (1. - part) * std::min(1., part * 8);
			p.setPen(QPen(
				Alpha(glow, opacity),
				S(2.4 * (1. - part) + 0.6)));
			p.drawPolygon(CatShape(
				center,
				radius * (1.06 + part * 0.62),
				0.012,
				seconds,
				i));
		}
	} else {
		struct Layer {
			float64 size = 0.;
			float64 wobble = 0.;
			float64 opacity = 0.;
		};
		constexpr Layer kLayers[] = {
			{ 0.42, 0.055, 0.13 },
			{ 0.26, 0.04, 0.22 },
			{ 0.12, 0.026, 0.42 },
		};
		p.setPen(Qt::NoPen);
		auto index = 0;
		for (const auto &layer : kLayers) {
			p.setBrush(Alpha(glow, layer.opacity));
			p.drawPolygon(CatShape(
				center,
				radius * (1.08 + layer.size * (0.25 + level)),
				layer.wobble * (0.35 + level),
				seconds * (1.2 - index * 0.2),
				index * 2));
			++index;
		}
	}
	p.setPen(Qt::NoPen);
	p.setBrush(look.accent);
	p.drawPolygon(CatShape(center, radius * 1.075, 0.004, seconds, 0.));
}

void PaintCallPerson(
		QPainter &p,
		QPointF center,
		float64 radius,
		float64 seconds,
		float64 level,
		float64 speaking,
		const CallLook &look) {
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	if (speaking > 0.01) {
		const auto glow = look.light ? look.accent : Themed(QColor(201, 184, 255));
		struct Layer {
			float64 size = 0.;
			float64 wobble = 0.;
			float64 opacity = 0.;
		};
		constexpr Layer kLayers[] = {
			{ 0.42, 0.055, 0.13 },
			{ 0.26, 0.04, 0.22 },
		};
		auto index = 0;
		for (const auto &layer : kLayers) {
			p.setBrush(Alpha(glow, layer.opacity * speaking));
			p.drawPolygon(CatShape(
				center,
				radius * (1.08 + layer.size * (0.25 + level) * speaking),
				layer.wobble * (0.35 + level),
				seconds * (1.2 - index * 0.2),
				index * 2));
			++index;
		}
	}
	p.setBrush(Alpha(look.accent, 0.42 + 0.58 * speaking));
	p.drawPolygon(CatShape(center, radius * 1.1, 0.004, seconds, 0.));
}

void PaintCallEars(
		QPainter &p,
		QRectF tile,
		float64 level,
		const CallLook &look) {
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	const auto side = S(58.);
	if (tile.width() < side * 3) {
		return;
	}
	const auto ear = [&](bool left, float64 height, QColor color) {
		const auto x = left ? tile.x() + S(26.) : tile.right() - S(26.);
		const auto sign = left ? 1. : -1.;
		const auto bottom = tile.y() + S(6.);
		auto path = QPainterPath();
		path.moveTo(x, bottom);
		path.lineTo(x + sign * S(5.), tile.y() - height + S(6.));
		path.quadTo(
			x + sign * S(7.),
			tile.y() - height,
			x + sign * S(13.),
			tile.y() - height + S(3.));
		path.quadTo(
			x + sign * S(36.),
			tile.y() - height * 0.45,
			x + sign * side,
			bottom);
		path.closeSubpath();
		p.setBrush(color);
		p.drawPath(path);
	};
	for (const auto left : { true, false }) {
		ear(left, S(24. + 8. * level), Alpha(look.accent, 0.35));
		ear(left, S(19. + 3. * level), look.accent);
	}
}

namespace {

[[nodiscard]] QString Initials(const QString &name) {
	auto result = QString();
	auto start = true;
	for (const auto ch : name) {
		if (ch.isSpace()) {
			start = true;
		} else if (start && ch.isLetterOrNumber()) {
			result.append(ch.toUpper());
			start = false;
			if (result.size() == 2) {
				break;
			}
		}
	}
	return result.isEmpty() ? u"?"_q : result;
}

} // namespace

QImage CallLetters(not_null<PeerData*> peer, int size) {
	struct Pair {
		QColor top;
		QColor bottom;
	};
	static const auto kPairs = std::array<Pair, 4>{ {
		{ QColor(142, 111, 240), QColor(90, 56, 196) },
		{ QColor(176, 116, 230), QColor(122, 63, 184) },
		{ QColor(122, 132, 245), QColor(78, 72, 200) },
		{ QColor(167, 139, 255), QColor(107, 73, 214) },
	} };
	const auto ratio = style::DevicePixelRatio();
	auto result = QImage(
		QSize(size, size) * ratio,
		QImage::Format_ARGB32_Premultiplied);
	result.setDevicePixelRatio(ratio);
	result.fill(Qt::transparent);
	auto p = QPainter(&result);
	auto hq = PainterHighQualityEnabler(p);
	const auto &pair = kPairs[peer->id.value % kPairs.size()];
	auto gradient = QLinearGradient(0, 0, 0, size);
	gradient.setColorAt(0., pair.top);
	gradient.setColorAt(1., pair.bottom);
	p.setPen(Qt::NoPen);
	p.setBrush(gradient);
	p.drawEllipse(QRectF(0, 0, size, size));
	p.setPen(QColor(255, 255, 255));
	p.setFont(style::font(
		std::max(int(size * 0.36), 8),
		style::FontFlag::Bold,
		0));
	p.drawText(QRect(0, 0, size, size), Initials(peer->name()), style::al_center);
	return result;
}

QColor CallVideoBackground() {
	return Window::Theme::IsNightMode()
		? Themed(QColor(35, 26, 60))
		: QColor(237, 230, 255);
}

const style::font &CallButtonFont() {
	return NameFont();
}

int CallButtonWidth(const QString &text) {
	return text.isEmpty()
		? I(56)
		: (I(18) + I(24) + I(10) + NameFont()->width(text) + I(22));
}

void PaintCallButton(
		QPainter &p,
		QSize size,
		const CallButtonLook &button,
		const CallLook &look,
		float64 over,
		float64 down) {
	auto hq = PainterHighQualityEnabler(p);
	const auto full = QRectF(QPointF(), QSizeF(size));
	const auto scale = 1. - 0.07 * down;
	p.save();
	p.translate(full.center());
	p.scale(scale, scale);
	p.translate(-full.center());

	const auto radius = S(18);
	const auto filled = button.red || button.accent;
	if (button.glass && !filled) {
		PaintCallGlass(p, full, radius, look);
	}
	p.setPen(Qt::NoPen);
	if (filled) {
		const auto color = button.red ? look.red : look.accent;
		p.setBrush(Lighter(color, 0.12 * over));
		p.drawRoundedRect(full, radius, radius);
	} else {
		if (over > 0.) {
			p.setBrush(Alpha(look.hover, over));
			p.drawRoundedRect(full, radius, radius);
		}
		if (button.level > 0.01) {
			auto path = QPainterPath();
			path.addRoundedRect(full, radius, radius);
			const auto height = full.height() * 0.85 * button.level;
			auto part = QPainterPath();
			part.addRect(QRectF(
				0,
				full.height() - height,
				full.width(),
				height));
			p.setBrush(Alpha(look.accent, 0.62));
			p.drawPath(path.intersected(part));
		}
	}
	const auto color = button.red
		? QColor(255, 255, 255)
		: button.accent
		? look.onAccent
		: button.disabled
		? Alpha(look.text, 0.5)
		: look.text;
	const auto icon = I(24);
	if (button.text.isEmpty()) {
		PaintCallIcon(p, button.icon, full.center(), icon, color);
	} else {
		PaintCallIcon(
			p,
			button.icon,
			QPointF(I(18) + icon / 2., full.center().y()),
			icon,
			color);
		p.setPen(color);
		p.setFont(NameFont());
		p.drawText(
			QRectF(I(18) + icon + I(10), 0, full.width(), full.height()),
			button.text,
			style::al_left);
	}
	p.restore();
}

void PaintCallCorner(
		QPainter &p,
		QSize size,
		const CallLook &look,
		float64 over) {
	auto hq = PainterHighQualityEnabler(p);
	const auto full = QRectF(QPointF(), QSizeF(size));
	const auto bg = look.light ? QColor(255, 255, 255) : QColor(58, 46, 92);
	p.setPen(Qt::NoPen);
	p.setBrush(anim::color(bg, look.accent, over * 0.4));
	const auto skip = S(1.);
	p.drawEllipse(full.marginsRemoved({ skip, skip, skip, skip }));
	PaintCallIcon(p, CallIcon::Up, full.center(), I(12), look.text);
}

CallBackdrop::CallBackdrop(
	not_null<PeerData*> peer,
	Fn<void()> changed,
	bool alwaysDark)
: _peer(peer)
, _changed(std::move(changed))
, _alwaysDark(alwaysDark) {
	_view = _peer->createUserpicView();
	_peer->loadUserpic();
	refresh();

	_peer->session().changes().peerUpdates(
		_peer,
		Data::PeerUpdate::Flag::Photo
	) | rpl::on_next([=] {
		_view = _peer->createUserpicView();
		_peer->loadUserpic();
		refresh();
	}, _lifetime);

	_peer->session().downloaderTaskFinished(
	) | rpl::on_next([=] {
		refresh();
	}, _lifetime);

	style::PaletteChanged() | rpl::on_next([=] {
		_dirty = true;
		if (_changed) {
			_changed();
		}
	}, _lifetime);
}

void CallBackdrop::refresh() {
	const auto cloud = _peer->userpicCloudImage(_view);
	const auto key = cloud ? cloud->cacheKey() : 0;
	if (_key == key && !_dirty) {
		return;
	}
	_key = key;
	_source = cloud ? *cloud : QImage();
	_photo = QImage();
	_dirty = true;
	if (_changed) {
		_changed();
	}
}

void CallBackdrop::prepareBase() {
	_dirty = false;
	_light = !_alwaysDark && !Window::Theme::IsNightMode();
	_frame = QImage();

	const auto size = QSize(kBaseWidth, kBaseHeight);
	auto gray = QImage();
	if (!_source.isNull()) {
		const auto scaled = _source.scaled(
			size,
			Qt::KeepAspectRatioByExpanding,
			Qt::SmoothTransformation);
		gray = scaled.copy(
			(scaled.width() - size.width()) / 2,
			(scaled.height() - size.height()) / 2,
			size.width(),
			size.height()).convertToFormat(QImage::Format_RGB32);
	}
	const auto lightness = [&](int x, int y) {
		if (!gray.isNull()) {
			const auto color = reinterpret_cast<const QRgb*>(
				gray.constScanLine(y))[x];
			const auto value = (0.213 * qRed(color)
				+ 0.715 * qGreen(color)
				+ 0.072 * qBlue(color)) / 255.;
			return std::clamp((value - 0.5) * 1.3 + 0.44, 0.06, 0.74);
		}
		const auto spot = [&](float64 cx, float64 cy, float64 r) {
			const auto dx = x / float64(kBaseWidth) - cx;
			const auto dy = (y / float64(kBaseHeight) - cy) * 0.7;
			return std::exp(-(dx * dx + dy * dy) / (r * r));
		};
		return std::clamp(
			0.14
				+ 0.52 * spot(0.72, 0.18, 0.34)
				+ 0.34 * spot(0.18, 0.72, 0.3)
				- 0.1 * spot(0.9, 0.95, 0.3),
			0.06,
			0.74);
	};
	const auto stops = std::array<std::pair<float64, QColor>, 4>{ {
		{ 0., Themed(QColor(90, 43, 224)) },
		{ 0.45, Themed(QColor(157, 107, 255)) },
		{ 0.75, Themed(QColor(198, 91, 224)) },
		{ 1., Themed(QColor(75, 43, 208)) },
	} };
	const auto tint = [&](float64 at) {
		for (auto i = 1; i != int(stops.size()); ++i) {
			if (at <= stops[i].first) {
				const auto from = stops[i - 1].first;
				return anim::color(
					stops[i - 1].second,
					stops[i].second,
					(at - from) / (stops[i].first - from));
			}
		}
		return stops.back().second;
	};
	auto result = QImage(size, QImage::Format_RGB32);
	for (auto y = 0; y != size.height(); ++y) {
		const auto row = reinterpret_cast<QRgb*>(result.scanLine(y));
		for (auto x = 0; x != size.width(); ++x) {
			const auto value = lightness(x, y);
			const auto color = tint(std::clamp(
				0.6 * x / size.width() + 0.4 * y / size.height(),
				0.,
				1.));
			const auto mix = [&](float64 part) {
				const auto hard = (part <= 0.5)
					? (2. * part * value)
					: (1. - 2. * (1. - part) * (1. - value));
				return 0.9 * hard + 0.1 * value;
			};
			const auto r = mix(color.redF());
			const auto g = mix(color.greenF());
			const auto b = mix(color.blueF());
			const auto level = 0.213 * r + 0.715 * g + 0.072 * b;
			const auto channel = [&](float64 part) {
				return int(std::clamp(
					(level + (part - level) * 1.4) * 255.,
					0.,
					255.));
			};
			row[x] = qRgb(channel(r), channel(g), channel(b));
		}
	}
	result = Images::BlurLargeImage(std::move(result), 12);
	{
		auto p = QPainter(&result);
		auto shade = QLinearGradient(0, 0, 0, size.height());
		if (_light) {
			shade.setColorAt(0., QColor(246, 242, 255, 184));
			shade.setColorAt(0.45, QColor(240, 234, 255, 138));
			shade.setColorAt(1., QColor(246, 242, 255, 210));
		} else {
			shade.setColorAt(0., Themed(QColor(14, 8, 30, 120)));
			shade.setColorAt(0.45, Themed(QColor(14, 8, 30, 70)));
			shade.setColorAt(1., Themed(QColor(10, 6, 22, 184)));
		}
		p.fillRect(result.rect(), shade);
	}
	// A second pass on a bigger copy, so that no pixel steps are seen.
	_base = Images::BlurLargeImage(result.scaled(
		size * kBaseScale,
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation), 8).convertToFormat(QImage::Format_RGB32);
}

void CallBackdrop::render(QSize size) {
	const auto ratio = style::DevicePixelRatio();
	if (_frame.size() != size * ratio) {
		_frame = QImage(size * ratio, QImage::Format_RGB32);
		_frame.setDevicePixelRatio(ratio);
	}
	const auto part = 0.5 - 0.5 * std::cos(M_PI * _seconds / kDriftSeconds);
	const auto extend = S(70.);
	const auto scale = 1.02 + 0.18 * part;
	const auto width = (size.width() + 2 * extend) * scale;
	const auto height = (size.height() + 2 * extend) * scale;
	const auto to = QRectF(
		(size.width() - width) / 2. + S(-22. + 48. * part),
		(size.height() - height) / 2. + S(-12. + 28. * part),
		width,
		height);
	auto p = QPainter(&_frame);
	p.setRenderHint(QPainter::SmoothPixmapTransform);
	p.setCompositionMode(QPainter::CompositionMode_Source);
	p.drawImage(to, _base);
}

void CallBackdrop::advance(crl::time now) {
	if (_last) {
		_seconds += std::min(now - _last, crl::time(200)) / 1000.;
	}
	_last = now;
	if (!_frame.isNull() && !_dirty) {
		render(_frame.size() / style::DevicePixelRatio());
	}
}

void CallBackdrop::paint(QPainter &p, QSize size, const QRegion &region) {
	if (_dirty || _base.isNull()) {
		prepareBase();
	}
	const auto ratio = style::DevicePixelRatio();
	if (_frame.size() != size * ratio) {
		render(size);
	}
	for (const auto &rect : region) {
		p.drawImage(
			rect,
			_frame,
			QRect(rect.topLeft() * ratio, rect.size() * ratio));
	}
}

void CallBackdrop::paintStill(QPainter &p, QRect rect) {
	if (_dirty || _base.isNull()) {
		prepareBase();
	}
	auto hq = PainterHighQualityEnabler(p);
	const auto full = _base.size();
	const auto part = full.width() * rect.height() / std::max(rect.width(), 1);
	const auto height = std::clamp(part, 1, full.height());
	p.drawImage(
		rect,
		_base,
		QRect(0, (full.height() - height) / 2, full.width(), height));
}

const QImage &CallBackdrop::photo(int size) {
	if (_photo.isNull() || _photoSize != size) {
		const auto ratio = style::DevicePixelRatio();
		_photoSize = size;
		_photo = _peer->hasUserpic()
			? PeerData::GenerateUserpicImage(
				_peer,
				_view,
				size * ratio,
				size * ratio / 2)
			: CallLetters(_peer, size);
		_photo.setDevicePixelRatio(ratio);
	}
	return _photo;
}

class CallSlide::Side final : public Ui::AbstractButton {
public:
	Side(QWidget *parent, bool accept)
	: AbstractButton(parent)
	, _isAccept(accept)
	, _text(accept
		? tr::lng_call_accept(tr::now)
		: tr::lng_call_decline(tr::now)) {
		setAccessibleName(_text);
	}

	void setCompact(bool compact) {
		_compact = compact;
		update();
	}
	// Without the round button in the middle: two usual big buttons.
	void setWide(bool wide) {
		_wide = wide;
		update();
	}
	[[nodiscard]] int countWidth(int available) const {
		return _compact
			? std::min(I(56), available)
			: std::min(
				I(20) + I(24) + I(10) + NameFont()->width(_text) + I(20),
				available);
	}

private:
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		auto hq = PainterHighQualityEnabler(p);
		const auto look = CallLookFor(false);
		const auto over = _over.value(isOver() ? 1. : 0.);
		if (_wide) {
			const auto fg = _isAccept ? look.onAccent : QColor(255, 255, 255);
			p.setPen(Qt::NoPen);
			p.setBrush(_isAccept ? look.accent : look.red);
			p.setOpacity(1. - .12 * over);
			p.drawRoundedRect(rect(), height() / 2., height() / 2.);
			p.setOpacity(1.);
			const auto text = NameFont()->width(_text);
			const auto full = I(24) + I(10) + text;
			const auto left = (width() - full) / 2;
			PaintCallIcon(
				p,
				_isAccept ? CallIcon::Phone : CallIcon::HangUp,
				QPointF(left + I(12), height() / 2.),
				I(24),
				fg);
			p.setPen(fg);
			p.setFont(NameFont());
			p.drawText(
				QRect(left + I(34), 0, text + I(10), height()),
				_text,
				QTextOption(Qt::AlignLeft | Qt::AlignVCenter));
			return;
		}
		if (over > 0.) {
			p.setPen(Qt::NoPen);
			p.setBrush(Alpha(look.hover, over));
			p.drawRoundedRect(rect(), height() / 2., height() / 2.);
		}
		const auto color = _isAccept
			? look.text
			: look.light
			? QColor(194, 42, 53)
			: QColor(255, 139, 146);
		const auto icon = _isAccept ? CallIcon::Phone : CallIcon::HangUp;
		if (_compact) {
			PaintCallIcon(p, icon, QRectF(rect()).center(), I(24), color);
			return;
		}
		const auto middle = height() / 2.;
		const auto iconLeft = _isAccept
			? (width() - I(20) - I(24))
			: I(20);
		PaintCallIcon(
			p,
			icon,
			QPointF(iconLeft + I(12), middle),
			I(24),
			color);
		p.setPen(color);
		p.setFont(NameFont());
		const auto skip = I(20) + I(24) + I(10);
		p.drawText(
			_isAccept
				? QRect(0, 0, width() - skip, height())
				: QRect(skip, 0, width() - skip, height()),
			_text,
			_isAccept
				? QTextOption(Qt::AlignRight | Qt::AlignVCenter)
				: QTextOption(Qt::AlignLeft | Qt::AlignVCenter));
	}
	void onStateChanged(State was, StateChangeSource source) override {
		const auto over = isOver();
		if (over != bool(was & StateFlag::Over)) {
			_over.start(
				[=] { update(); },
				over ? 0. : 1.,
				over ? 1. : 0.,
				st::universalDuration);
		}
	}

	const bool _isAccept = false;
	const QString _text;
	Ui::Animations::Simple _over;
	bool _compact = false;
	bool _wide = false;

};

CallSlide::CallSlide(
	QWidget *parent,
	Fn<void()> accept,
	Fn<void()> decline)
: RpWidget(parent)
, _accept(std::move(accept))
, _decline(std::move(decline))
, _left(Ui::CreateChild<Side>(this, false))
, _right(Ui::CreateChild<Side>(this, true))
, _knob(Ui::CreateChild<Ui::RpWidget>(this)) {
	_left->setClickedCallback([=] { _decline(); });
	_right->setClickedCallback([=] { _accept(); });
	Features::Get().slideAnswer.value() | rpl::on_next([=](bool slides) {
		_slides = slides;
		_knob->setVisible(slides);
		_left->setWide(!slides);
		_right->setWide(!slides);
		if (!size().isEmpty()) {
			placeSides();
			update();
		}
	}, lifetime());
	_knob->resize(I(64), I(64));
	_knob->setCursor(style::cur_pointer);
	_knob->paintRequest() | rpl::on_next([=] {
		paintKnob();
	}, _knob->lifetime());
	_knob->events() | rpl::on_next([=](not_null<QEvent*> e) {
		knobEvent(e);
	}, _knob->lifetime());
}

void CallSlide::setCompact(bool compact) {
	if (_compact != compact) {
		_compact = compact;
		_left->setCompact(compact);
		_right->setCompact(compact);
	}
}

void CallSlide::tick(float64 seconds) {
	_seconds = seconds;
	if (!_pressed) {
		_knob->update();
	}
}

int CallSlide::range() const {
	return std::max((width() - _knob->width()) / 2 - I(10), 1);
}

void CallSlide::knobEvent(not_null<QEvent*> e) {
	const auto type = e->type();
	if (type == QEvent::MouseButtonPress) {
		const auto mouse = static_cast<QMouseEvent*>(e.get());
		if (mouse->button() == Qt::LeftButton) {
			_back.stop();
			_pressed = mouse->globalPosition().toPoint().x() - int(_shift);
		}
	} else if (type == QEvent::MouseMove && _pressed) {
		const auto mouse = static_cast<QMouseEvent*>(e.get());
		_shift = std::clamp(
			mouse->globalPosition().toPoint().x() - *_pressed,
			-range(),
			range());
		placeKnob();
	} else if (type == QEvent::MouseButtonRelease && _pressed) {
		_pressed = std::nullopt;
		const auto part = _shift / range();
		const auto from = _shift;
		_back.start([=](float64 value) {
			_shift = value;
			placeKnob();
		}, from, 0., st::slideDuration, anim::easeOutCirc);
		if (part > 0.66) {
			_accept();
		} else if (part < -0.66) {
			_decline();
		}
	}
}

void CallSlide::placeKnob() {
	_knob->move(
		(width() - _knob->width()) / 2 + int(base::SafeRound(_shift)),
		(height() - _knob->height()) / 2);
	_knob->update();
}

void CallSlide::resizeEvent(QResizeEvent *e) {
	placeSides();
}

void CallSlide::placeSides() {
	const auto pad = I(10);
	if (!_slides) {
		const auto one = (width() - 3 * pad) / 2;
		const auto high = height() - 2 * pad;
		_left->setGeometry(pad, pad, one, high);
		_right->setGeometry(width() - pad - one, pad, one, high);
		return;
	}
	const auto available = range() - I(4);
	const auto top = (height() - _knob->height()) / 2;
	const auto side = _knob->height();
	const auto left = _left->countWidth(available);
	const auto right = _right->countWidth(available);
	_left->setGeometry(pad, top, left, side);
	_right->setGeometry(width() - pad - right, top, right, side);
	placeKnob();
}

void CallSlide::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	const auto look = CallLookFor(false);
	PaintCallGlass(p, QRectF(rect()), height() / 2., look);
	if (!_compact && _slides) {
		const auto away = I(32) + I(20);
		const auto middle = QRectF(rect()).center();
		const auto delta = QPointF(away, 0);
		PaintCallIcon(p, CallIcon::Left, middle - delta, I(18), look.sub);
		PaintCallIcon(p, CallIcon::Right, middle + delta, I(18), look.sub);
	}
}

void CallSlide::paintKnob() {
	auto p = QPainter(_knob);
	auto hq = PainterHighQualityEnabler(p);
	const auto look = CallLookFor(false);
	const auto part = std::clamp(-_shift / range() * 1.5, 0., 1.);
	const auto full = QRectF(_knob->rect());
	p.setPen(Qt::NoPen);
	p.setBrush(anim::color(look.accent, look.red, part));
	p.drawEllipse(full);

	// Shakes for a moment, then rests.
	const auto moment = std::fmod(_seconds, 1.5) / 1.5;
	const auto angle = (_pressed || moment > 0.5)
		? 0.
		: (std::sin(moment * 2. * M_PI * 5.) * 13. * std::sin(moment * 2. * M_PI));
	p.translate(full.center());
	p.rotate(angle);
	PaintCallIcon(
		p,
		CallIcon::Phone,
		QPointF(),
		I(28),
		anim::color(look.onAccent, QColor(255, 255, 255), part));
}

} // namespace Ayra
