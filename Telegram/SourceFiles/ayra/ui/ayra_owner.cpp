// AyraGram: the crystal cat beside the name of the owner of AyraGram.
#include "ayra/ui/ayra_owner.h"

#include "data/data_peer.h"
#include "data/data_peer_id.h"
#include "lang/lang_keys.h"
#include "ui/painter.h"
#include "ui/power_saving.h"
#include "ui/style/style_core_scale.h"

#include <QtGui/QPainterPath>

#include <cmath>

namespace Ayra {
namespace {

constexpr auto kOwnerId = uint64(6287051660);
constexpr auto kLoop = crl::time(3000);
constexpr auto kFrame = crl::time(33);
constexpr auto kPi = 3.14159265358979323846;

// The drawing is made in a space of 84 x 98.
constexpr auto kDrawingWidth = 84.;
constexpr auto kDrawingHeight = 98.;
constexpr auto kCrystalScale = 1.42;
constexpr auto kButtonHeight = 26;

const auto kPoints = std::array<QPointF, 9>{ {
	{ -27, -4 }, { -22, -31 }, { -9, -20 }, { 9, -20 }, { 22, -31 },
	{ 27, -4 }, { 19, 17 }, { 0, 27 }, { -19, 17 },
} };
constexpr auto kColors = std::array<uint32, 9>{ {
	0xffd9c8ff, 0xffa37bff, 0xfff0e8ff, 0xffb893ff, 0xff7a48ee,
	0xff5a2cd6, 0xff7f4ff3, 0xff6233dc, 0xff9f77ff,
} };

[[nodiscard]] int IconHeight(int nameHeight) {
	return nameHeight;
}

[[nodiscard]] int IconWidth(int height) {
	return int(std::ceil(height * kDrawingWidth / kDrawingHeight));
}

[[nodiscard]] QPainterPath CrystalPath() {
	auto result = QPainterPath();
	result.addPolygon(QPolygonF(
		QList<QPointF>(kPoints.begin(), kPoints.end())));
	result.closeSubpath();
	return result;
}

void SetupCrystal(QPainter &p, double height) {
	const auto scale = height / kDrawingHeight;
	p.scale(scale, scale);
	p.translate(kDrawingWidth / 2., 59.);
	p.scale(kCrystalScale, kCrystalScale);
}

// Everything that never moves, painted once for each size.
[[nodiscard]] const QImage &Crystal(int height) {
	static auto Cache = base::flat_map<int, QImage>();
	const auto ratio = style::DevicePixelRatio();
	const auto key = height * 8 + ratio;
	const auto i = Cache.find(key);
	if (i != end(Cache)) {
		return i->second;
	}
	auto image = QImage(
		QSize(IconWidth(height), height) * ratio,
		QImage::Format_ARGB32_Premultiplied);
	image.setDevicePixelRatio(ratio);
	image.fill(Qt::transparent);
	{
		auto p = QPainter(&image);
		auto hq = PainterHighQualityEnabler(p);

		p.save();
		SetupCrystal(p, height);
		for (auto k = 0; k != int(kPoints.size()); ++k) {
			const auto color = QColor::fromRgba(kColors[k]);
			// Thin sides of the same color, or the seams shine through.
			p.setPen(QPen(color, 0.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
			p.setBrush(color);
			p.drawPolygon(QPolygonF({
				QPointF(0, -2),
				kPoints[k],
				kPoints[(k + 1) % kPoints.size()],
			}));
		}
		if (height * ratio >= 40) {
			p.setPen(QPen(QColor(255, 255, 255, 115), 0.7));
			for (const auto &point : kPoints) {
				p.drawLine(QPointF(0, -2), point);
			}
		}
		p.restore();

		p.save();
		const auto scale = height / kDrawingHeight;
		p.scale(scale, scale);
		p.translate(kDrawingWidth / 2., 16.);
		p.scale(0.86, 0.86);
		auto crown = QPainterPath(QPointF(-20, 10));
		crown.lineTo(-25, -11);
		crown.lineTo(-12, -2);
		crown.lineTo(0, -17);
		crown.lineTo(12, -2);
		crown.lineTo(25, -11);
		crown.lineTo(20, 10);
		crown.quadTo(0, 15, -20, 10);
		crown.closeSubpath();
		auto gold = QLinearGradient(0, -17, 0, 13);
		gold.setColorAt(0., QColor(0xff, 0xf0, 0xb0));
		gold.setColorAt(.55, QColor(0xff, 0xc2, 0x3d));
		gold.setColorAt(1., QColor(0xe9, 0x8a, 0x12));
		p.setPen(QPen(QColor(0x5b, 0x2a, 0x00, 90), 1.5));
		p.setBrush(gold);
		p.drawPath(crown);
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(0x8b, 0x3d, 0xff));
		p.drawEllipse(QPointF(0, 3), 4.2, 4.2);
		p.setBrush(QColor(0xff, 0x7a, 0xd9));
		p.drawEllipse(QPointF(-12, 4.5), 2.6, 2.6);
		p.drawEllipse(QPointF(12, 4.5), 2.6, 2.6);
		p.restore();
	}
	return Cache.emplace(key, std::move(image)).first->second;
}

void PaintSparkle(QPainter &p, QPointF center, double radius, double shown) {
	if (shown <= 0.) {
		return;
	}
	radius *= 0.6 + 0.4 * shown;
	auto path = QPainterPath(center - QPointF(0, radius));
	path.quadTo(center, center + QPointF(radius, 0));
	path.quadTo(center, center + QPointF(0, radius));
	path.quadTo(center, center - QPointF(radius, 0));
	path.quadTo(center, center - QPointF(0, radius));
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(255, 255, 255, int(255 * shown)));
	p.drawPath(path);
}

// The progress goes from 0 to 1, both look the same as the resting icon.
void PaintIcon(QPainter &p, QPoint position, int height, double progress) {
	const auto moving = (progress > 0. && progress < 1.);
	p.save();
	p.translate(position);
	p.drawImage(0, 0, Crystal(height));
	auto hq = PainterHighQualityEnabler(p);

	p.save();
	SetupCrystal(p, height);
	if (moving) {
		// A band of light runs over the crystal in the first part.
		const auto run = std::min(progress / 0.6, 1.);
		const auto x = -52. + 104. * run;
		static const auto crystal = CrystalPath();
		auto band = QPainterPath(QPointF(x + 14, -40));
		band.lineTo(x + 24, -40);
		band.lineTo(x - 4, 40);
		band.lineTo(x - 14, 40);
		band.closeSubpath();
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(255, 255, 255, 175));
		p.drawPath(band.intersected(crystal));
	}
	const auto dark = QColor(0x1c, 0x0d, 0x42);
	const auto blink = (moving && progress > 0.7 && progress < 0.82)
		? std::max(std::abs(progress - 0.76) / 0.06, 0.15)
		: 1.;
	p.setPen(Qt::NoPen);
	p.setBrush(dark);
	for (const auto left : { -15, 7 }) {
		p.drawRoundedRect(
			QRectF(left, -8 * blink, 8, 16 * blink),
			4,
			4 * blink);
	}
	p.restore();

	if (moving) {
		const auto scale = height / kDrawingHeight;
		p.scale(scale, scale);
		const auto wave = [&](double shift) {
			return std::max(std::sin((progress * 2. + shift) * kPi), 0.);
		};
		PaintSparkle(p, { 74, 26 }, 10, wave(0.));
		PaintSparkle(p, { 8, 38 }, 7, wave(1.));
	}
	p.restore();
}

[[nodiscard]] bool Still() {
	return anim::Disabled() || On(PowerSaving::kEmojiStatus);
}

} // namespace

bool IsOwner(PeerData *peer) {
	return peer
		&& peer->isUser()
		&& (peerToUser(peer->id).bare == kOwnerId);
}

int OwnerIcon::Skip(int nameHeight) {
	return IconWidth(IconHeight(nameHeight)) + style::ConvertScale(4);
}

int OwnerIcon::paint(
		QPainter &p,
		QPoint position,
		int nameHeight,
		Fn<void()> repaint,
		bool still) {
	still = still || Still();
	if (!still && !_moved && repaint) {
		_moved = true;
		_moving.start(std::move(repaint), 0., 1., kLoop);
	}
	const auto height = IconHeight(nameHeight);
	PaintIcon(
		p,
		position + QPoint(0, (nameHeight - height) / 2),
		height,
		still ? 1. : _moving.value(1.));
	return Skip(nameHeight);
}

OwnerMark::OwnerMark(QWidget *parent, int nameHeight)
: RpWidget(parent)
, _nameHeight(nameHeight) {
	setAttribute(Qt::WA_TransparentForMouseEvents);
	resize(OwnerIcon::Skip(nameHeight), nameHeight);
}

void OwnerMark::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	_icon.paint(p, QPoint(), _nameHeight, [=] { update(); }, false);
}

OwnerButton::OwnerButton(QWidget *parent, Fn<bool()> paused)
: AbstractButton(parent)
, _paused(std::move(paused))
, _timer([=] {
	if (!Still() && !(_paused && _paused())) {
		update();
	}
}) {
	const auto height = style::ConvertScale(kButtonHeight);
	resize(IconWidth(height), height);
	setAccessibleName(tr::ayra_OwnerOfAyraGram(tr::now));
	shownValue() | rpl::on_next([=](bool shown) {
		if (shown) {
			_timer.callEach(kFrame);
		} else {
			_timer.cancel();
		}
	}, lifetime());
}

void OwnerButton::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	if (Still()) {
		PaintIcon(p, QPoint(), height(), 1.);
		return;
	}
	const auto now = crl::now();
	if (!(_paused && _paused())) {
		// A break is not a jump in the movement.
		_time += _last ? std::min(now - _last, 3 * kFrame) : 0;
	}
	_last = now;
	PaintIcon(p, QPoint(), height(), (_time % kLoop) / double(kLoop));
}

} // namespace Ayra
