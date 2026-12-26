// AyraGram: the screen shown when no chat is open.
#pragma once

#include "base/timer.h"
#include "ui/effects/animations.h"
#include "ui/rp_widget.h"

#include <array>

class QPainterPath;

namespace Ayra {

[[nodiscard]] QPainterPath CatHead();

class EmptyChat final : public Ui::RpWidget {
public:
	explicit EmptyChat(QWidget *parent);

	// Shows the screen, fading the content in if it was concealed before.
	void reveal();
	void conceal();
	void finishReveal();

	// The cat hops, for example when a new message comes.
	void greet();

protected:
	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void leaveEventHook(QEvent *e) override;

private:
	static constexpr auto kRows = 4;

	struct Row {
		Ui::Animations::Simple over;
		Ui::Animations::Simple down;
	};

	[[nodiscard]] QRect cardRect() const;
	[[nodiscard]] QRect rowRect(int index) const;
	[[nodiscard]] int rowAt(QPoint position) const;
	void setSelected(int index);
	void setPressed(int index);
	void toggle(Ui::Animations::Simple &animation, bool shown);
	void validateBackground();

	[[nodiscard]] QRect catRect() const;
	void updateCat();
	void setAwake(bool awake);
	void look();
	void blink();
	void wink();
	void hop();
	void paintCat(QPainter &p, QRect rect);

	std::array<Row, kRows> _rows;
	int _selected = -1;
	int _pressed = -1;
	bool _revealed = false;
	Ui::Animations::Simple _reveal;
	QImage _background;

	// The cat.
	base::Timer _lookTimer;
	base::Timer _blinkTimer;
	Ui::Animations::Basic _moving;
	Ui::Animations::Simple _sleeping;
	Ui::Animations::Simple _winking;
	Ui::Animations::Simple _blinking;
	Ui::Animations::Simple _hopping;
	Ui::Animations::Simple _dreaming;
	QPoint _cursor;
	QPointF _eyes;
	QPointF _eyesTo;
	crl::time _cursorMoved = 0;
	crl::time _movingLast = 0;
	bool _awake = true;
	bool _winked = true;
	bool _catPressed = false;

};

} // namespace Ayra
