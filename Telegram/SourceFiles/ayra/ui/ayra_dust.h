// This is the source code of AyraGram for Desktop.
#pragma once

#include "ui/effects/animations.h"
#include "ui/rp_widget.h"

namespace Ui {

// Deleted messages fall apart into dust. Only the area around
// the message is painted, on the CPU, in about a millisecond.
class DustEffect final : public RpWidget {
public:
	explicit DustEffect(QWidget *parent);

	void add(QImage snapshot, QRect rect);
	void finish();

	[[nodiscard]] bool active() const;
	[[nodiscard]] rpl::producer<> allDone() const;

private:
	struct Item {
		QImage snapshot;
		QImage canvas;
		QRect rect;
		crl::time started = 0;
		int cell = 0;
	};

	void paintEvent(QPaintEvent *e) override;
	[[nodiscard]] QRect area(const Item &item) const;
	void render(Item &item, float64 progress) const;
	bool tick(crl::time now);

	std::vector<Item> _items;
	Animations::Basic _animation;
	rpl::event_stream<> _allDone;

};

} // namespace Ui
