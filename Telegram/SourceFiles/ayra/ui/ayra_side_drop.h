// AyraGram: the place where a dragged chat can be dropped to open on the side.
#pragma once

#include "ui/effects/animations.h"
#include "ui/rp_widget.h"

namespace Ayra {

class SideDrop final : public Ui::RpWidget {
public:
	explicit SideDrop(QWidget *parent);

	[[nodiscard]] bool dropped() const {
		return _dropped;
	}

protected:
	void paintEvent(QPaintEvent *e) override;
	void dragEnterEvent(QDragEnterEvent *e) override;
	void dragLeaveEvent(QDragLeaveEvent *e) override;
	void dropEvent(QDropEvent *e) override;

private:
	void setOver(bool over);

	Ui::Animations::Simple _overAnimation;
	bool _over = false;
	bool _dropped = false;

};

} // namespace Ayra
