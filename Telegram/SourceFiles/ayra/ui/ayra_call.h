// AyraGram: the look of the call screen.
#pragma once

#include "ui/abstract_button.h"
#include "ui/effects/animations.h"
#include "ui/rp_widget.h"
#include "ui/userpic_view.h"

class PeerData;

namespace Ayra {

struct CallLook {
	bool light = false;
	QColor text;
	QColor sub;
	QColor accent;
	QColor onAccent;
	QColor glass;
	QColor line;
	QColor hover;
	QColor red;
};
[[nodiscard]] CallLook CallLookFor(bool overVideo);

enum class CallIcon {
	Microphone,
	MicrophoneOff,
	Camera,
	Screen,
	AddPeople,
	Phone,
	HangUp,
	Close,
	Lock,
	Left,
	Right,
	Up,
	People,
	More,
	Message,
	Hand,
	Bell,
	Settings,
};
void PaintCallIcon(
	QPainter &p,
	CallIcon icon,
	QPointF center,
	int size,
	const QColor &color);

void PaintCallGlass(
	QPainter &p,
	QRectF rect,
	float64 radius,
	const CallLook &look);

// How loud both sides are, already smoothed, from 0 to 1.
struct CallVoices {
	float64 remote = 0.;
	float64 mine = 0.;
};
[[nodiscard]] CallVoices CallVoicesNow();

// The light in the shape of the cat around the photo.
void PaintCallCat(
	QPainter &p,
	QPointF center,
	float64 radius,
	float64 seconds,
	float64 level,
	bool calling,
	const CallLook &look);

// A photo of someone in a group call, inside of the cat.
void PaintCallPerson(
	QPainter &p,
	QPointF center,
	float64 radius,
	float64 seconds,
	float64 level,
	float64 speaking,
	const CallLook &look);
void PaintCallEars(
	QPainter &p,
	QRectF tile,
	float64 level,
	const CallLook &look);
[[nodiscard]] QColor CallVideoBackground();

// Purple letters for those without a photo.
[[nodiscard]] QImage CallLetters(not_null<PeerData*> peer, int size);

struct CallButtonLook {
	CallIcon icon = CallIcon::Phone;
	QString text;
	bool accent = false;
	bool red = false;
	bool glass = false;
	float64 level = 0.;
	bool disabled = false;
};
void PaintCallButton(
	QPainter &p,
	QSize size,
	const CallButtonLook &button,
	const CallLook &look,
	float64 over,
	float64 down);
void PaintCallCorner(
	QPainter &p,
	QSize size,
	const CallLook &look,
	float64 over);
[[nodiscard]] int CallButtonWidth(const QString &text);
[[nodiscard]] const style::font &CallButtonFont();

// The photo of the other side, blurred, purple and slowly moving.
class CallBackdrop final {
public:
	CallBackdrop(
		not_null<PeerData*> peer,
		Fn<void()> changed,
		bool alwaysDark = false);

	void advance(crl::time now);
	void paint(QPainter &p, QSize size, const QRegion &region);
	void paintStill(QPainter &p, QRect rect);
	[[nodiscard]] const QImage &photo(int size);

private:
	void refresh();
	void prepareBase();
	void render(QSize size);

	const not_null<PeerData*> _peer;
	const Fn<void()> _changed;
	const bool _alwaysDark = false;
	Ui::PeerUserpicView _view;
	qint64 _key = 0;
	QImage _source;
	QImage _base;
	QImage _frame;
	QImage _photo;
	int _photoSize = 0;
	bool _light = false;
	bool _dirty = true;
	float64 _seconds = 0.;
	crl::time _last = 0;

	rpl::lifetime _lifetime;

};

// "Slide to answer".
class CallSlide final : public Ui::RpWidget {
public:
	CallSlide(
		QWidget *parent,
		Fn<void()> accept,
		Fn<void()> decline);

	void setCompact(bool compact);
	void tick(float64 seconds);

private:
	class Side;

	void resizeEvent(QResizeEvent *e) override;
	void paintEvent(QPaintEvent *e) override;

	void knobEvent(not_null<QEvent*> e);
	void placeKnob();
	void placeSides();
	void paintKnob();
	[[nodiscard]] int range() const;

	const Fn<void()> _accept;
	const Fn<void()> _decline;
	const not_null<Side*> _left;
	const not_null<Side*> _right;
	const not_null<Ui::RpWidget*> _knob;
	Ui::Animations::Simple _back;
	std::optional<int> _pressed;
	float64 _shift = 0.;
	float64 _seconds = 0.;
	bool _compact = false;
	bool _slides = true;

};

} // namespace Ayra
