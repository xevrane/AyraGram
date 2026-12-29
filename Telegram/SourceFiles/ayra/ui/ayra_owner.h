// AyraGram: the crystal cat beside the name of the owner of AyraGram.
#pragma once

#include "ui/abstract_button.h"
#include "ui/effects/animations.h"
#include "base/timer.h"

class PeerData;

namespace Ayra {

// Goes by the account ID, so names and photos can't be used to copy it.
[[nodiscard]] bool IsOwner(PeerData *peer);

// The small icon in lists and messages. It moves once and then rests.
class OwnerIcon final {
public:
	// With the space before the name.
	[[nodiscard]] static int Skip(int nameHeight);

	int paint(
		QPainter &p,
		QPoint position,
		int nameHeight,
		Fn<void()> repaint,
		bool still);

private:
	Ui::Animations::Simple _moving;
	bool _moved = false;

};

// The small icon beside a name that is a widget of its own.
class OwnerMark final : public Ui::RpWidget {
public:
	OwnerMark(QWidget *parent, int nameHeight);

protected:
	void paintEvent(QPaintEvent *e) override;

private:
	const int _nameHeight = 0;
	OwnerIcon _icon;

};

// The large icon in the profile. It keeps moving.
class OwnerButton final : public Ui::AbstractButton {
public:
	OwnerButton(QWidget *parent, Fn<bool()> paused);

protected:
	void paintEvent(QPaintEvent *e) override;

private:
	const Fn<bool()> _paused;
	base::Timer _timer;
	crl::time _time = 0;
	crl::time _last = 0;

};

} // namespace Ayra
