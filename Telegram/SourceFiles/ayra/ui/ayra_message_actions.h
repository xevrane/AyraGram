// AyraGram: the row of buttons beside the message under the cursor.
#pragma once

#include "base/timer.h"
#include "data/data_msg_id.h"
#include "ui/effects/animations.h"
#include "ui/rp_widget.h"
#include "ui/widgets/tooltip.h"

#include <array>

namespace Ayra {

class MessageActions final
	: public Ui::RpWidget
	, private Ui::AbstractTooltipShower {
public:
	enum class Action : uchar {
		Reply,
		Forward,
		Copy,
		Edit,
		Pin,
		Unpin,
		Select,
		Delete,
		More,
	};
	struct Handlers {
		Fn<QColor()> accent;
		Fn<std::vector<Action>(FullMsgId)> list;
		Fn<void(Action, FullMsgId, QPoint)> run;
		Fn<void()> left;
	};
	struct Place {
		FullMsgId id;
		QRect bubble;
		int visibleTop = 0;
		int visibleBottom = 0;
		int skip = 0; // Space beside the bubble taken by other buttons.
		int heart = 0; // The reaction button goes after this row.
		bool onTheLeft = false;
	};

	MessageActions(QWidget *parent, Handlers handlers);
	~MessageActions();

	void showAt(const Place &place);
	void hideSoon();
	void hideNow();
	[[nodiscard]] bool underCursor() const;
	[[nodiscard]] int heartShift(FullMsgId id) const;

protected:
	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void enterEventHook(QEnterEvent *e) override;
	void leaveEventHook(QEvent *e) override;

private:
	static constexpr auto kMax = 4;

	struct Button {
		Action action = Action::More;
		Ui::Animations::Simple over;
	};

	QString tooltipText() const override;
	QPoint tooltipPos() const override;
	bool tooltipWindowActive() const override;

	void toggle(bool shown);
	void setSelected(int index);
	[[nodiscard]] int buttonAt(QPoint position) const;
	[[nodiscard]] QRect buttonRect(int index) const;
	[[nodiscard]] QRect countGeometry(
		const Place &place,
		bool *beside = nullptr) const;

	const Handlers _handlers;

	FullMsgId _id;
	QRect _bubble;
	FullMsgId _heartId;
	int _heartShift = 0;
	std::array<Button, kMax> _buttons;
	int _count = 0;
	int _selected = -1;
	int _pressed = -1;
	bool _onTheLeft = false;
	bool _shown = false;
	Ui::Animations::Simple _showing;
	base::Timer _hideTimer;

};

} // namespace Ayra
