// AyraGram: every chat colours the window with its own picture.
#include "ayra/ui/ayra_tint.h"

#include "ayra/ayra_features.h"
#include "data/data_changes.h"
#include "data/data_peer.h"
#include "data/data_wall_paper.h"
#include "dialogs/dialogs_key.h"
#include "main/main_session.h"
#include "mainwidget.h"
#include "ui/chat/chat_style.h"
#include "ui/chat/chat_theme.h"
#include "ui/empty_userpic.h"
#include "ui/painter.h"
#include "ui/userpic_view.h"
#include "window/themes/window_theme.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"
#include "styles/style_chat.h"
#include "styles/style_dialogs.h"

#include <cmath>

namespace Ayra {
namespace {

constexpr auto kDuration = crl::time(700);
constexpr auto kBrandHue = 5.122987; // The hue of #b5a0fc in OKLCH, radians.
constexpr auto kSample = 24;
constexpr auto kBins = 36;
constexpr auto kPi = 3.14159265358979323846;

struct Lch {
	float64 l = 0.;
	float64 c = 0.;
	float64 h = 0.;
};

[[nodiscard]] float64 ToLinear(float64 value) {
	return (value <= 0.04045)
		? (value / 12.92)
		: std::pow((value + 0.055) / 1.055, 2.4);
}

[[nodiscard]] float64 FromLinear(float64 value) {
	return (value <= 0.0031308)
		? (value * 12.92)
		: (1.055 * std::pow(value, 1. / 2.4) - 0.055);
}

[[nodiscard]] Lch ToLch(QColor color) {
	const auto r = ToLinear(color.redF());
	const auto g = ToLinear(color.greenF());
	const auto b = ToLinear(color.blueF());
	const auto l = std::cbrt(
		0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b);
	const auto m = std::cbrt(
		0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b);
	const auto s = std::cbrt(
		0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
	const auto x = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s;
	const auto y = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s;
	return {
		.l = 0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s,
		.c = std::hypot(x, y),
		.h = std::atan2(y, x),
	};
}

[[nodiscard]] QColor FromLch(Lch value, int alpha = 255) {
	const auto x = value.c * std::cos(value.h);
	const auto y = value.c * std::sin(value.h);
	const auto cube = [](float64 v) { return v * v * v; };
	const auto l = cube(value.l + 0.3963377774 * x + 0.2158037573 * y);
	const auto m = cube(value.l - 0.1055613458 * x - 0.0638541728 * y);
	const auto s = cube(value.l - 0.0894841775 * x - 1.2914855480 * y);
	const auto channel = [](float64 v) {
		return int(base::SafeRound(
			FromLinear(std::clamp(v, 0., 1.)) * 255.));
	};
	return QColor(
		channel(4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s),
		channel(-1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s),
		channel(-0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s),
		alpha);
}

[[nodiscard]] QPointF Direction(float64 hue) {
	return { std::cos(hue), std::sin(hue) };
}

// The most noticeable hue of the picture, if it has one.
[[nodiscard]] std::optional<float64> MainHue(const QImage &image) {
	const auto small = image.scaled(
		kSample,
		kSample,
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation
	).convertToFormat(QImage::Format_ARGB32);
	auto bins = std::array<QPointF, kBins>();
	auto weights = std::array<float64, kBins>();
	for (auto y = 0; y != small.height(); ++y) {
		for (auto x = 0; x != small.width(); ++x) {
			const auto color = small.pixelColor(x, y);
			if (color.alpha() < 128) {
				continue;
			}
			const auto lch = ToLch(color);
			if (lch.c < 0.025 || lch.l < 0.12) {
				continue;
			}
			const auto turn = lch.h / (2 * kPi);
			const auto part = turn - std::floor(turn);
			const auto bin = std::min(int(part * kBins), kBins - 1);
			bins[bin] += Direction(lch.h) * lch.c;
			weights[bin] += lch.c;
		}
	}
	auto best = QPointF();
	auto bestWeight = 0.;
	for (auto i = 0; i != kBins; ++i) {
		const auto was = (i + kBins - 1) % kBins;
		const auto next = (i + 1) % kBins;
		const auto weight = weights[was] + weights[i] + weights[next];
		if (weight > bestWeight) {
			bestWeight = weight;
			best = bins[was] + bins[i] + bins[next];
		}
	}
	return (bestWeight > kSample * kSample * 0.004)
		? std::make_optional(std::atan2(best.y(), best.x()))
		: std::nullopt;
}

[[nodiscard]] auto &Registry() {
	static auto result = base::flat_map<
		not_null<Window::SessionController*>,
		not_null<Tint*>>();
	return result;
}

Tint *Latest = nullptr;

// Whether the chosen theme is the usual purple one.
[[nodiscard]] bool Brand() {
	const auto accent = ToLch(st::windowActiveTextFg->c);
	const auto distance = std::remainder(accent.h - kBrandHue, 2 * kPi);
	return (accent.c > 0.04) && (std::abs(distance) < 0.12);
}

} // namespace

QImage RenderGlow(QSize size, QColor top, QColor middle, QColor edge) {
	const auto power = Features::Glow();
	const auto change = [&](QColor color) {
		const auto channel = [&](int from, int till) {
			return std::clamp(
				int(base::SafeRound(from + (till - from) * power)),
				0,
				255);
		};
		return QColor(
			channel(edge.red(), color.red()),
			channel(edge.green(), color.green()),
			channel(edge.blue(), color.blue()));
	};
	top = change(top);
	middle = change(middle);
	const auto ratio = style::DevicePixelRatio();
	auto result = QImage(size * ratio, QImage::Format_RGB32);
	result.setDevicePixelRatio(ratio);
	result.fill(edge);
	auto p = QPainter(&result);
	auto gradient = QRadialGradient(QPointF(), 1.);
	gradient.setColorAt(0., top);
	gradient.setColorAt(.55, middle);
	gradient.setColorAt(1., edge);
	p.save();
	p.translate(size.width() / 2., 0.);
	p.scale(
		std::max(style::ConvertScale(900) * 1., size.width() * 0.72),
		std::max(style::ConvertScale(560) * 1., size.height() * 0.8));
	p.fillRect(QRectF(-1., 0., 2., 1.), gradient);
	p.restore();

	// A barely visible grain hides the steps between the dark shades.
	constexpr auto kTile = 128;
	auto tile = QImage(kTile, kTile, QImage::Format_ARGB32_Premultiplied);
	auto seed = uint32(0x9e3779b9);
	for (auto y = 0; y != kTile; ++y) {
		const auto line = reinterpret_cast<uint32*>(tile.scanLine(y));
		for (auto x = 0; x != kTile; ++x) {
			seed ^= seed << 13;
			seed ^= seed >> 17;
			seed ^= seed << 5;
			const auto value = (seed >> 24) % 4;
			line[x] = qRgba(value, value, value, value);
		}
	}
	tile.setDevicePixelRatio(ratio);
	p.fillRect(QRect(QPoint(), size), QBrush(tile));
	return result;
}

Tint::Tint(
	not_null<Window::SessionController*> controller,
	Fn<void()> refreshStyle)
: _controller(controller)
, _refreshStyle(std::move(refreshStyle))
, _from(Direction(kBrandHue))
, _to(_from) {
	Registry().emplace(controller, this);
	Latest = this;

	// Every chat stays purple. To color each chat by its own picture,
	// pass controller->activeChatValue() peers to setPeer() here.

	style::PaletteChanged() | rpl::on_next([=] {
		_glow = _glowFrom = QImage();
	}, _lifetime);

	_started = true;
}

Tint::~Tint() {
	Registry().remove(_controller);
	if (Latest == this) {
		Latest = Registry().empty() ? nullptr : Registry().begin()->second.get();
	}
}

Tint *Tint::For(not_null<Window::SessionController*> controller) {
	const auto i = Registry().find(controller);
	return (i != end(Registry())) ? i->second.get() : nullptr;
}

void Tint::setPeer(PeerData *peer) {
	Latest = this;
	if (_peer == peer) {
		return;
	}
	_peer = peer;
	_peerLifetime.destroy();
	if (peer) {
		peer->session().changes().peerUpdates(
			peer,
			Data::PeerUpdate::Flag::Photo
		) | rpl::on_next([=] {
			refresh();
		}, _peerLifetime);
	}
	refresh();
}

void Tint::refresh() {
	if (!_peer || _peer->isSelf() || _peer->isRepliesChat()) {
		change(Direction(kBrandHue));
		return;
	}
	const auto peer = _peer->userpicPaintingPeer();
	if (!peer->hasUserpic()) {
		const auto colors = Ui::EmptyUserpic::UserpicColor(
			peer->colorIndex());
		change(Direction(ToLch(colors.color1->c).h));
		return;
	}
	const auto view = _peerLifetime.make_state<Ui::PeerUserpicView>(
		peer->createUserpicView());
	const auto check = [=] {
		const auto image = peer->userpicCloudImage(*view);
		if (!image || image->isNull()) {
			return false;
		}
		change(Direction(MainHue(*image).value_or(kBrandHue)));
		return true;
	};
	if (!check()) {
		peer->loadUserpic();
		const auto waiting = _peerLifetime.make_state<rpl::lifetime>();
		peer->session().downloaderTaskFinished(
		) | rpl::on_next([=] {
			if (check()) {
				waiting->destroy();
			}
		}, *waiting);
	}
}

QPointF Tint::current() const {
	const auto progress = _progress.value(1.);
	return _from * (1. - progress) + _to * progress;
}

void Tint::change(QPointF to) {
	if ((to - _to).manhattanLength() < 0.01) {
		return;
	}
	if (!_glow.isNull()) {
		// Fade from what is on the screen right now.
		const auto shown = _progress.value(1.);
		if (shown < 1. && _glowFrom.size() == _glow.size()) {
			auto p = QPainter(&_glowFrom);
			p.setOpacity(shown);
			p.drawImage(0, 0, _glow);
		} else {
			_glowFrom = std::move(_glow);
		}
		_glow = QImage();
	}
	_from = current();
	_to = to;
	_progress.stop();
	if (!_started) {
		return;
	}
	_progress.start([=] { tick(); }, 0., 1., kDuration, anim::easeOutCubic);
	tick();
}

void Tint::tick() {
	_refreshStyle();
	_updates.fire({});
	if (const auto content = _controller->widget()->sessionContent()) {
		content->update();
	}
	if (!_progress.animating()) {
		_glowFrom = QImage();
	}
}

QColor Tint::apply(QColor color) const {
	if (!Window::Theme::IsNightMode()) {
		return color;
	}
	const auto direction = current();
	auto lch = ToLch(color);
	lch.c *= std::hypot(direction.x(), direction.y());
	lch.h += std::atan2(direction.y(), direction.x()) - kBrandHue;
	return FromLch(lch, color.alpha());
}

void Tint::adjust(not_null<style::palette*> palette) const {
	if (!Window::Theme::IsNightMode()) {
		return;
	}
	const auto change = [&](const style::color &color) {
		const auto now = apply(color->c);
		color.set(
			uchar(now.red()),
			uchar(now.green()),
			uchar(now.blue()),
			uchar(now.alpha()));
	};
	change(palette->msgOutBg());
	change(palette->msgInServiceFg());
	change(palette->msgOutServiceFg());
	change(palette->msgOutDateFg());
	change(palette->msgInReplyBarColor());
	change(palette->msgOutReplyBarColor());
	change(palette->msgInMonoFg());
	change(palette->msgOutMonoFg());
	change(palette->msgFileInBg());
	change(palette->msgFileInBgOver());
	change(palette->msgFileOutBg());
	change(palette->msgFileThumbLinkOutFg());
	change(palette->msgWaveformInActive());
	change(palette->msgWaveformInInactive());
	change(palette->msgWaveformOutActive());
	change(palette->msgWaveformOutInactive());
	change(palette->historyTextOutFg());
	change(palette->historyLinkInFg());
	change(palette->historyLinkOutFg());
	change(palette->historyOutIconFg());
	change(palette->historySendingOutIconFg());
	change(palette->windowActiveTextFg());
	change(palette->windowBgActive());

	// Selected messages.
	change(palette->msgInBgSelected());
	change(palette->msgOutBgSelected());
	change(palette->msgSelectOverlay());
	change(palette->msgServiceBgSelected());
	change(palette->msgDateImgBgSelected());
	change(palette->msgInMonoFgSelected());
	change(palette->msgOutMonoFgSelected());
	change(palette->msgFileInBgSelected());
	change(palette->msgFileOutBgSelected());
	change(palette->msgWaveformInInactiveSelected());
	change(palette->msgWaveformOutInactiveSelected());
	change(palette->historyLinkInFgSelected());
	change(palette->historyLinkOutFgSelected());
}

bool Tint::paintGlow(
		QPainter &p,
		not_null<Ui::ChatTheme*> theme,
		QSize size,
		QRect clip) {
	if (size.isEmpty()
		|| !Window::Theme::IsNightMode()
		|| !Brand()
		|| theme != _controller->defaultChatTheme().get()
		|| !Data::IsThemeWallPaper(Window::Theme::Background()->paper())) {
		return false;
	}
	const auto full = size * style::DevicePixelRatio();
	const auto strength = Features::Get().glow.current();
	if (_glow.size() != full || _glowStrength != strength) {
		_glowStrength = strength;
		const auto power = std::hypot(_to.x(), _to.y());
		const auto hue = std::atan2(_to.y(), _to.x());
		_glow = RenderGlow(
			size,
			FromLch({ .27, .062 * power, hue }),
			FromLch({ .19, .024 * power, hue }),
			QColor(0x0e, 0x0d, 0x12));
	}
	const auto shown = _progress.value(1.);
	p.save();
	p.setClipRect(clip);
	if (shown < 1. && _glowFrom.size() == full) {
		p.drawImage(0, 0, _glowFrom);
		p.setOpacity(shown);
	}
	p.drawImage(0, 0, _glow);
	p.restore();
	return true;
}

QColor Themed(QColor purple) {
	if (!Window::Theme::IsNightMode()) {
		return purple;
	}
	static auto last = QRgb();
	static auto brand = true;
	static auto shift = 0.;
	static auto power = 1.;
	static auto ready = base::flat_map<QRgb, QColor>();
	const auto accent = st::windowActiveTextFg->c;
	if (last != accent.rgba()) {
		last = accent.rgba();
		brand = Brand();
		const auto now = ToLch(accent);
		shift = now.h - kBrandHue;
		power = std::min(now.c / ToLch(QColor(0xb5, 0xa0, 0xfc)).c, 1.);
		ready.clear();
	}
	if (brand) {
		return purple;
	}
	const auto i = ready.find(purple.rgba());
	if (i != end(ready)) {
		return i->second;
	}
	auto lch = ToLch(purple);
	lch.c *= power;
	lch.h += shift;
	return ready.emplace(
		purple.rgba(),
		FromLch(lch, purple.alpha())).first->second;
}

QColor Accent(not_null<Window::SessionController*> controller) {
	const auto base = Window::Theme::IsNightMode()
		? Themed(QColor(0xb5, 0xa0, 0xfc))
		: st::windowBgActive->c;
	const auto tint = Tint::For(controller);
	return tint ? tint->apply(base) : base;
}

QColor SelectedRowBg() {
	return CurrentTint(st::dialogsBgActive->c);
}

QColor CurrentTint(QColor color) {
	return Latest ? Latest->apply(color) : color;
}

QColor CurrentAccent() {
	return Window::Theme::IsNightMode()
		? CurrentTint(Themed(QColor(0xb5, 0xa0, 0xfc)))
		: st::windowBgActive->c;
}

const style::RoundCheckbox &SelectionCheck() {
	// Frames of a checkbox are cached by its style, so one style for a color.
	struct Entry {
		explicit Entry(QColor color)
		: bg(color)
		, value(st::msgSelectionCheck) {
			value.bgActive = bg.color();
		}
		style::owned_color bg;
		style::RoundCheckbox value;
	};
	static auto entries = base::flat_map<QRgb, std::unique_ptr<Entry>>();
	const auto color = CurrentTint(st::msgSelectionCheck.bgActive->c);
	auto &entry = entries[color.rgba()];
	if (!entry) {
		entry = std::make_unique<Entry>(color);
	}
	return entry->value;
}

} // namespace Ayra
