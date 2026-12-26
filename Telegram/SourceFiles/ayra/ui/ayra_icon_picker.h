// This file is part of AyraGram Desktop.
#pragma once

#include "ui/effects/animations.h"
#include "ui/rp_widget.h"

namespace Ayra {

class IconPicker final : public Ui::RpWidget {
public:
	explicit IconPicker(QWidget *parent);

private:
	struct Icon {
		QString id;
		QString name;
		QImage image;
		Ui::Animations::Simple over;
	};

	int resizeGetHeight(int width) override;
	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void leaveEventHook(QEvent *e) override;

	[[nodiscard]] QRect cell(int index) const;
	[[nodiscard]] int at(QPoint position) const;
	void setSelected(int index);

	std::vector<Icon> _icons;
	int _selected = -1;

};

// Shows the chosen icon in the window, the taskbar and the tray.
void ApplyAppIcon();

} // namespace Ayra
