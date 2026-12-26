// This is the source code of AyraGram for Desktop.
#include "ayra/ui/ayra_dust.h"

#include "ui/painter.h"
#include "ui/style/style_core.h"

namespace Ui {
namespace {

constexpr auto kDuration = crl::time(950);
constexpr auto kMaxCells = 14000;
constexpr auto kSpread = 44;

[[nodiscard]] uint32 Mix(uint32 value) {
	value ^= value >> 16;
	value *= 0x7feb352dU;
	value ^= value >> 15;
	value *= 0x846ca68bU;
	return value ^ (value >> 16);
}

} // namespace

DustEffect::DustEffect(QWidget *parent)
: RpWidget(parent)
, _animation([=](crl::time now) { return tick(now); }) {
	setAttribute(Qt::WA_TransparentForMouseEvents);
	setGeometry(parent->rect());
	hide();
}

bool DustEffect::active() const {
	return !_items.empty();
}

rpl::producer<> DustEffect::allDone() const {
	return _allDone.events();
}

QRect DustEffect::area(const Item &item) const {
	const auto spread = style::ConvertScale(kSpread);
	return item.rect.marginsAdded({ spread, spread, spread, spread });
}

void DustEffect::add(QImage snapshot, QRect rect) {
	if (snapshot.isNull() || rect.isEmpty()) {
		return;
	}
	auto item = Item();
	item.snapshot = std::move(snapshot).convertToFormat(
		QImage::Format_ARGB32_Premultiplied);
	const auto pixels = float64(item.snapshot.width())
		* item.snapshot.height();
	item.cell = std::max(
		style::ConvertScale(2) * style::DevicePixelRatio(),
		int(std::ceil(std::sqrt(pixels / kMaxCells))));
	item.rect = rect;
	item.started = crl::now();
	_items.push_back(std::move(item));

	setGeometry(parentWidget()->rect());
	show();
	raise();
	if (!_animation.animating()) {
		_animation.start();
	}
	update();
}

void DustEffect::finish() {
	if (_items.empty()) {
		return;
	}
	_items.clear();
	_animation.stop();
	hide();
	_allDone.fire({});
}

bool DustEffect::tick(crl::time now) {
	for (auto i = begin(_items); i != end(_items);) {
		update(area(*i));
		if (now >= i->started + kDuration) {
			i = _items.erase(i);
		} else {
			++i;
		}
	}
	if (_items.empty()) {
		// The receiver may destroy the effect.
		crl::on_main(this, [=] {
			if (_items.empty()) {
				hide();
				_allDone.fire({});
			}
		});
		return false;
	}
	return true;
}

void DustEffect::render(Item &item, float64 progress) const {
	const auto ratio = item.snapshot.devicePixelRatio();
	const auto spread = int(style::ConvertScale(kSpread) * ratio);
	const auto width = item.snapshot.width();
	const auto height = item.snapshot.height();
	const auto full = QSize(width + 2 * spread, height + 2 * spread);
	if (item.canvas.size() != full) {
		item.canvas = QImage(full, QImage::Format_ARGB32_Premultiplied);
		item.canvas.setDevicePixelRatio(ratio);
	}
	item.canvas.fill(Qt::transparent);

	const auto cell = item.cell;
	const auto from = reinterpret_cast<const uint32*>(
		item.snapshot.constBits());
	const auto fromLine = item.snapshot.bytesPerLine() / 4;
	const auto to = reinterpret_cast<uint32*>(item.canvas.bits());
	const auto toLine = item.canvas.bytesPerLine() / 4;
	auto index = uint32(1);
	for (auto y = 0; y < height; y += cell) {
		for (auto x = 0; x < width; x += cell) {
			const auto random = Mix(index++);
			const auto a = (random & 0x3FF) / 1023.;
			const auto b = ((random >> 10) & 0x3FF) / 1023.;
			const auto c = ((random >> 20) & 0x3FF) / 1023.;

			// The message falls apart from left to right.
			const auto delay = 0.38 * x / width + 0.12 * a;
			const auto time = std::clamp((progress - delay) / 0.5, 0., 1.);
			if (time >= 1.) {
				continue;
			}
			const auto moved = time * time;
			const auto left = x + spread
				+ int(moved * (b * 1.5 - 0.5) * spread);
			const auto top = y + spread - int(moved * (c * 1.3 - 0.3) * spread);
			const auto alpha = uint32(256 * (1. - time));
			const auto columns = std::min(cell, width - x);
			const auto rows = std::min(cell, height - y);
			if (left < 0
				|| top < 0
				|| left + columns > full.width()
				|| top + rows > full.height()) {
				continue;
			}
			for (auto row = 0; row != rows; ++row) {
				const auto source = from + (y + row) * fromLine + x;
				const auto target = to + (top + row) * toLine + left;
				for (auto column = 0; column != columns; ++column) {
					const auto pixel = source[column];
					if (!pixel) {
						continue;
					}
					const auto rb = ((pixel & 0xFF00FFU) * alpha) >> 8;
					const auto ag = ((pixel >> 8) & 0xFF00FFU) * alpha;
					target[column] = (rb & 0xFF00FFU) | (ag & 0xFF00FF00U);
				}
			}
		}
	}
}

void DustEffect::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	const auto now = crl::now();
	for (auto &item : _items) {
		const auto rect = area(item);
		if (!rect.intersects(e->rect())) {
			continue;
		}
		render(item, std::clamp(
			(now - item.started) / float64(kDuration),
			0.,
			1.));
		p.drawImage(rect.topLeft(), item.canvas);
	}
}

} // namespace Ui
