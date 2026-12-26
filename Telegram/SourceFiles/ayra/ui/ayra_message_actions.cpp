// AyraGram: the row of buttons beside the message under the cursor.
#include "ayra/ui/ayra_message_actions.h"

#include "ayra/ui/ayra_tint.h"
#include "lang/lang_keys.h"
#include "ui/painter.h"
#include "window/themes/window_theme.h"
#include "styles/style_menu_icons.h"
#include "styles/style_widgets.h"
#include "styles/palette.h"

#include <QtGui/QCursor>
#include <QtGui/QtEvents>
#include <QtWidgets/QApplication>

namespace Ayra {
namespace {

constexpr auto kFade = crl::time(160);
constexpr auto kHideDelay = crl::time(400);
constexpr auto kTooltipDelay = crl::time(500);

constexpr auto kButtonWidth = 34;
constexpr auto kButtonHeight = 30;
constexpr auto kPadding = 2;
constexpr auto kRadius = 12;
constexpr auto kButtonRadius = 9;
constexpr auto kSkip = 6;
constexpr auto kGap = 4;
constexpr auto kShift = 6;

[[nodiscard]] int S(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] const style::icon &Icon(MessageActions::Action action) {
	using Action = MessageActions::Action;
	switch (action) {
	case Action::Reply: return st::menuIconReply;
	case Action::Forward: return st::menuIconForward;
	case Action::Copy: return st::menuIconCopy;
	case Action::Edit: return st::menuIconEdit;
	case Action::Pin: return st::menuIconPin;
	case Action::Unpin: return st::menuIconUnpin;
	case Action::Select: return st::menuIconSelect;
	case Action::Delete: return st::menuIconDelete;
	case Action::More: return st::menuIconReply;
	}
	Unexpected("Action in Ayra::Icon.");
}

[[nodiscard]] QString Name(MessageActions::Action action) {
	using Action = MessageActions::Action;
	switch (action) {
	case Action::Reply: return tr::lng_context_reply_msg(tr::now);
	case Action::Forward: return tr::lng_context_forward_msg(tr::now);
	case Action::Copy: return tr::lng_context_copy_text(tr::now);
	case Action::Edit: return tr::lng_context_edit_msg(tr::now);
	case Action::Pin: return tr::lng_context_pin_msg(tr::now);
	case Action::Unpin: return tr::lng_context_unpin_msg(tr::now);
	case Action::Select: return tr::lng_context_select_msg(tr::now);
	case Action::Delete: return tr::lng_context_delete_msg(tr::now);
	case Action::More: return tr::lng_profile_action_short_more(tr::now);
	}
	Unexpected("Action in Ayra::Name.");
}

} // namespace

MessageActions::MessageActions(QWidget *parent, Handlers handlers)
: RpWidget(parent)
, _handlers(std::move(handlers))
, _hideTimer([=] {
	if (!underCursor()) {
		toggle(false);
	}
}) {
	setMouseTracking(true);
	hide();
}

MessageActions::~MessageActions() = default;

bool MessageActions::underCursor() const {
	return _shown
		&& !isHidden()
		&& rect().contains(mapFromGlobal(QCursor::pos()));
}

int MessageActions::heartShift(FullMsgId id) const {
	return (id && id == _heartId) ? _heartShift : 0;
}

QRect MessageActions::countGeometry(
		const Place &place,
		bool *besideOut) const {
	const auto width = _count * S(kButtonWidth) + 2 * S(kPadding);
	const auto height = S(kButtonHeight) + 2 * S(kPadding);
	const auto outer = parentWidget()->width();
	const auto edge = S(kSkip);
	const auto left = place.onTheLeft
		? (place.bubble.x() - place.skip - S(kGap) - width)
		: (place.bubble.x() + place.bubble.width() + place.skip + S(kGap));
	const auto beside = place.onTheLeft
		? (left - place.heart >= edge)
		: (left + width + place.heart <= outer - edge);
	if (besideOut) {
		*besideOut = beside;
	}
	const auto bottom = std::min(
		place.bubble.y() + place.bubble.height(),
		place.visibleBottom - edge);
	if (beside) {
		return QRect(
			left,
			std::max(bottom - height, place.visibleTop + edge),
			width,
			height);
	}
	// No room beside the bubble, so sit on its top edge.
	const auto over = place.onTheLeft
		? (place.bubble.x() + S(kRadius))
		: (place.bubble.x() + place.bubble.width() - S(kRadius) - width);
	return QRect(
		std::clamp(over, edge, std::max(outer - edge - width, edge)),
		std::max(place.bubble.y() - height * 2 / 3, place.visibleTop + edge),
		width,
		height);
}

void MessageActions::showAt(const Place &place) {
	const auto same = _shown && (_id == place.id) && (_bubble == place.bubble);
	if (!same) {
		const auto list = _handlers.list(place.id);
		if (list.empty()) {
			hideNow();
			return;
		}
		const auto another = (_id != place.id);
		_id = place.id;
		_bubble = place.bubble;
		_onTheLeft = place.onTheLeft;
		_count = std::min(int(list.size()), kMax);
		for (auto i = 0; i != _count; ++i) {
			_buttons[i].action = list[i];
			_buttons[i].over.stop();
		}
		_selected = _pressed = -1;
		if (another) {
			_shown = false;
			_showing.stop();
		}
	}
	auto beside = false;
	const auto geometry = countGeometry(place, &beside);
	const auto shift = !beside
		? 0
		: place.onTheLeft
		? -(place.bubble.x() - place.skip - geometry.x())
		: (geometry.x() + geometry.width()
			- place.bubble.x() - place.bubble.width() - place.skip);
	_heartId = place.id;
	_heartShift = shift;
	_hideTimer.cancel();
	setGeometry(geometry);
	toggle(true);
}

void MessageActions::hideSoon() {
	if (_shown && !_hideTimer.isActive()) {
		_hideTimer.callOnce(kHideDelay);
	}
}

void MessageActions::hideNow() {
	_hideTimer.cancel();
	_showing.stop();
	_shown = false;
	_id = FullMsgId();
	_selected = _pressed = -1;
	hide();
}

void MessageActions::toggle(bool shown) {
	if (_shown == shown) {
		return;
	}
	_shown = shown;
	setAttribute(Qt::WA_TransparentForMouseEvents, !shown);
	if (shown) {
		show();
		raise();
	}
	_showing.start([=] {
		update();
		if (!_shown && !_showing.animating()) {
			hideNow();
		}
	}, shown ? 0. : 1., shown ? 1. : 0., kFade, anim::easeOutCubic);
}

QRect MessageActions::buttonRect(int index) const {
	return QRect(
		S(kPadding) + index * S(kButtonWidth),
		S(kPadding),
		S(kButtonWidth),
		S(kButtonHeight));
}

int MessageActions::buttonAt(QPoint position) const {
	if (!rect().contains(position)) {
		return -1;
	}
	const auto index = (position.x() - S(kPadding)) / S(kButtonWidth);
	return std::clamp(index, 0, _count - 1);
}

void MessageActions::setSelected(int index) {
	if (_selected == index) {
		return;
	}
	const auto was = std::exchange(_selected, index);
	const auto start = [&](int i, bool over) {
		_buttons[i].over.start(
			[=] { update(); },
			over ? 0. : 1.,
			over ? 1. : 0.,
			kFade,
			anim::easeOutCubic);
	};
	if (was >= 0) {
		start(was, false);
	}
	if (index >= 0) {
		start(index, true);
		Ui::Tooltip::Show(kTooltipDelay, this);
	} else {
		Ui::Tooltip::Hide();
	}
	setCursor((index >= 0) ? style::cur_pointer : style::cur_default);
}

QString MessageActions::tooltipText() const {
	return (_selected >= 0) ? Name(_buttons[_selected].action) : QString();
}

QPoint MessageActions::tooltipPos() const {
	return QCursor::pos();
}

bool MessageActions::tooltipWindowActive() const {
	return window()->isActiveWindow();
}

void MessageActions::enterEventHook(QEnterEvent *e) {
	_hideTimer.cancel();
	return RpWidget::enterEventHook(e);
}

void MessageActions::leaveEventHook(QEvent *e) {
	setSelected(-1);
	hideSoon();
	if (_handlers.left) {
		_handlers.left();
	}
	return RpWidget::leaveEventHook(e);
}

void MessageActions::mouseMoveEvent(QMouseEvent *e) {
	setSelected(buttonAt(e->pos()));
}

void MessageActions::mousePressEvent(QMouseEvent *e) {
	if (e->button() == Qt::LeftButton) {
		setSelected(buttonAt(e->pos()));
		_pressed = _selected;
		update();
	}
}

void MessageActions::mouseReleaseEvent(QMouseEvent *e) {
	const auto pressed = std::exchange(_pressed, -1);
	update();
	if (e->button() != Qt::LeftButton
		|| pressed < 0
		|| pressed != buttonAt(e->pos())) {
		return;
	}
	Ui::Tooltip::Hide();
	const auto action = _buttons[pressed].action;
	const auto id = _id;
	const auto run = _handlers.run;
	const auto position = mapToGlobal(
		buttonRect(pressed).bottomLeft() + QPoint(0, S(kSkip)));
	if (action != Action::More) {
		toggle(false);
	}
	// May destroy this widget, so nothing after it.
	run(action, id, position);
}

void MessageActions::paintEvent(QPaintEvent *e) {
	const auto shown = _showing.value(_shown ? 1. : 0.);
	if (shown <= 0.) {
		return;
	}
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);
	p.setOpacity(shown);
	p.translate((_onTheLeft ? 1. : -1.) * (1. - shown) * S(kShift), 0.);

	const auto dark = Window::Theme::IsNightMode();
	const auto line = float64(st::lineWidth);
	const auto half = line / 2.;
	p.setPen(QPen(dark ? Themed(QColor(0x2f, 0x2a, 0x3d)) : st::shadowFg->c, line));
	p.setBrush(dark ? Themed(QColor(0x1a, 0x17, 0x22)) : st::windowBg->c);
	p.drawRoundedRect(
		QRectF(rect()).marginsRemoved({ half, half, half, half }),
		S(kRadius),
		S(kRadius));

	const auto accent = _handlers.accent();
	for (auto i = 0; i != _count; ++i) {
		const auto action = _buttons[i].action;
		const auto over = _buttons[i].over.value((_selected == i) ? 1. : 0.);
		const auto active = (action == Action::Delete)
			? st::attentionButtonFg->c
			: accent;
		const auto inner = buttonRect(i);
		if (over > 0.) {
			auto bg = active;
			bg.setAlphaF(((_pressed == i) ? .24 : .14) * over);
			p.setPen(Qt::NoPen);
			p.setBrush(bg);
			p.drawRoundedRect(inner, S(kButtonRadius), S(kButtonRadius));
		}
		const auto color = anim::color(st::menuIconColor->c, active, over);
		if (action == Action::More) {
			const auto size = S(3) + S(1) / 2.;
			const auto step = size + S(3);
			const auto center = QRectF(inner).center();
			p.setPen(Qt::NoPen);
			p.setBrush(color);
			for (auto j = -1; j != 2; ++j) {
				p.drawEllipse(
					QPointF(center.x() + j * step, center.y()),
					size / 2.,
					size / 2.);
			}
		} else {
			Icon(action).paintInCenter(p, inner, color);
		}
	}
}

} // namespace Ayra
