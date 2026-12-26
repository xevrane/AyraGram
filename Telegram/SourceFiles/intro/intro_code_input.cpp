/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "intro/intro_code_input.h"

#include "lang/lang_keys.h"
#include "base/timer.h"
#include "ui/effects/shake_animation.h"
#include "ui/widgets/popup_menu.h"
#include "ui/abstract_button.h"
#include "ui/painter.h"
#include "ui/rect.h"

#include "styles/style_basic.h"
#include "styles/style_intro.h"
#include "styles/style_layers.h" // boxRadius
#include "styles/palette.h"

#include <QtCore/QRegularExpression>
#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>

namespace Ui {
namespace {

constexpr auto kDigitNone = int(-1);
constexpr auto kMaxDigitsCount = 32;
constexpr auto kCaretBlink = crl::time(530);

[[nodiscard]] int Circular(int left, int right) {
	return ((left % right) + right) % right;
}

class Shaker final {
public:
	explicit Shaker(not_null<Ui::RpWidget*> widget);

	void shake();

private:
	const not_null<Ui::RpWidget*> _widget;
	Ui::Animations::Simple _animation;

};

Shaker::Shaker(not_null<Ui::RpWidget*> widget)
: _widget(widget) {
}

void Shaker::shake() {
	if (_animation.animating()) {
		return;
	}
	_animation.start(DefaultShakeCallback([=, x = _widget->x()](int shift) {
		_widget->moveToLeft(x + shift, _widget->y());
	}), 0., 1., st::shakeDuration);
}

} // namespace

class CodeDigit final : public Ui::AbstractButton {
public:
	explicit CodeDigit(not_null<Ui::RpWidget*> widget);

	void setDigit(int digit);
	[[nodiscard]] int digit() const;

	enum class State {
		Normal,
		Active,
		Error,
	};
	void setState(State state);
	void shake();
	void setHidden(bool hidden);

protected:
	void paintEvent(QPaintEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;

private:
	Shaker _shaker;
	Ui::Animations::Simple _animation;
	int _dataDigit = kDigitNone;
	int _viewDigit = kDigitNone;
	bool _hidden = false;

	State _state = State::Normal;
	QColor _borderFrom;
	float64 _borderWidthFrom = 0.;
	Ui::Animations::Simple _stateAnimation;

	bool _caretShown = false;
	Ui::Animations::Simple _caretAnimation;
	base::Timer _caretTimer;

	void toggleCaret(bool shown);
	[[nodiscard]] QColor borderColorFor(State state) const;
	[[nodiscard]] float64 borderWidthFor(State state) const;
	[[nodiscard]] QColor borderColor() const;
	[[nodiscard]] float64 borderWidth() const;

};

CodeDigit::CodeDigit(not_null<Ui::RpWidget*> widget)
: Ui::AbstractButton(widget)
, _shaker(this)
, _caretTimer([=] { toggleCaret(!_caretShown); }) {
}

void CodeDigit::setDigit(int digit) {
	if ((_dataDigit == digit) && _animation.animating()) {
		return;
	}
	_dataDigit = digit;
	if (_viewDigit != digit) {
		_animation.stop();
		if (digit == kDigitNone) {
			_animation.start([=](float64 value) {
				update();
				if (!value) {
					_viewDigit = digit;
				}
			}, 1., 0., st::introCodeDigitDuration);
		} else {
			_viewDigit = digit;
			_animation.start([=] { update(); }, 0, 1., st::introCodeDigitDuration);
		}
	}
}

int CodeDigit::digit() const {
	return _dataDigit;
}

void CodeDigit::setState(State state) {
	if (_state == state) {
		if (state == State::Active) {
			toggleCaret(true);
			_caretTimer.callEach(kCaretBlink);
		}
		return;
	}
	_borderFrom = borderColor();
	_borderWidthFrom = borderWidth();
	_state = state;
	_stateAnimation.stop();
	_stateAnimation.start(
		[=] { update(); },
		0.,
		1.,
		st::introCodeDigitDuration,
		anim::easeOutCubic);
	if (state == State::Active) {
		toggleCaret(true);
		_caretTimer.callEach(kCaretBlink);
	} else {
		_caretTimer.cancel();
		toggleCaret(false);
	}
}

void CodeDigit::toggleCaret(bool shown) {
	if (_caretShown == shown) {
		return;
	}
	_caretShown = shown;
	_caretAnimation.start(
		[=] { update(); },
		shown ? 0. : 1.,
		shown ? 1. : 0.,
		st::introCodeDigitDuration);
}

QColor CodeDigit::borderColorFor(State state) const {
	return (state == State::Active)
		? st::windowActiveTextFg->c
		: (state == State::Error)
		? st::activeLineFgError->c
		: st::sliderBgInactive->c;
}

float64 CodeDigit::borderWidthFor(State state) const {
	return (state == State::Normal)
		? st::introCodeDigitBorder
		: st::introCodeDigitBorderActive;
}

QColor CodeDigit::borderColor() const {
	const auto progress = _stateAnimation.value(1.);
	const auto now = borderColorFor(_state);
	return (progress < 1.) ? anim::color(_borderFrom, now, progress) : now;
}

float64 CodeDigit::borderWidth() const {
	const auto progress = _stateAnimation.value(1.);
	const auto now = borderWidthFor(_state);
	return _borderWidthFrom + (now - _borderWidthFrom) * progress;
}

void CodeDigit::setHidden(bool hidden) {
	_hidden = hidden;
	update();
}

void CodeDigit::shake() {
	_shaker.shake();
}

void CodeDigit::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);

	{
		auto hq = PainterHighQualityEnabler(p);
		const auto border = (_state == State::Normal
			&& !_stateAnimation.animating())
			? borderWidthFor(State::Normal)
			: borderWidth();
		const auto half = border / 2.;
		const auto radius = st::introCodeDigitRadius - half;
		p.setPen(QPen(borderColor(), border));
		p.setBrush(st::windowBg);
		p.drawRoundedRect(
			QRectF(rect()).marginsRemoved({ half, half, half, half }),
			radius,
			radius);
	}

	const auto caret = _caretAnimation.value(_caretShown ? 1. : 0.);
	if (_viewDigit == kDigitNone && caret > 0.) {
		const auto size = st::introCodeCaretSize;
		p.setOpacity(caret);
		p.fillRect(
			(width() - size.width()) / 2,
			(height() - size.height()) / 2,
			size.width(),
			size.height(),
			st::windowActiveTextFg);
		p.setOpacity(1.);
	}

	if (_viewDigit == kDigitNone) {
		return;
	}
	const auto hiding = (_dataDigit == kDigitNone);
	const auto progress = _animation.value(1.);

	if (hiding) {
		p.setOpacity(progress * progress);
		const auto center = rect().center();
		p.setTransform(QTransform()
			.translate(center.x(), center.y())
			.scale(progress, progress)
			.translate(-center.x(), -center.y()));
	} else {
		p.setOpacity(progress);
		constexpr auto kSlideDistanceRatio = 0.2;
		const auto distance = rect().height() * kSlideDistanceRatio;
		p.translate(0, (distance * (1. - progress)));
	}
	if (_hidden) {
		auto hq = PainterHighQualityEnabler(p);
		const auto radius = st::introCodeDigitFont->height / 6.;
		p.setPen(Qt::NoPen);
		p.setBrush(st::windowFg);
		p.drawEllipse(QRectF(rect()).center(), radius, radius);
		return;
	}
	p.setFont(st::introCodeDigitFont);
	p.setPen(st::windowFg);
	p.drawText(rect(), QString::number(_viewDigit), style::al_center);
}

void CodeDigit::mouseReleaseEvent(QMouseEvent *e) {
	QGuiApplication::inputMethod()->show();
	Ui::AbstractButton::mouseReleaseEvent(e);
}

CodeInput::CodeInput(QWidget *parent)
: Ui::RpWidget(parent) {
	setFocusPolicy(Qt::StrongFocus);
	setAttribute(Qt::WA_InputMethodEnabled);
	setInputMethodHints(Qt::ImhDigitsOnly
		| Qt::ImhNoPredictiveText
		| Qt::ImhSensitiveData);
}

QString CodeInput::accessibilityName() {
	return tr::lng_code_ph(tr::now);
}

QString CodeInput::accessibilityValue() const {
	return _hiddenDigits ? QString() : collectDigits();
}

void CodeInput::setHiddenDigits(bool hidden) {
	_hiddenDigits = hidden;
	for (const auto &digit : _digits) {
		digit->setHidden(hidden);
	}
}

void CodeInput::setDigitsCountMax(int digitsCount) {
	digitsCount = std::clamp(digitsCount, 1, kMaxDigitsCount);
	_digitsCountMax = digitsCount;

	_digits.clear();
	_currentIndex = 0;

	const auto digitWidth = std::min(
		int(st::introCodeDigitWidth),
		(st::introNextButton.width
			- st::introCodeDigitSkip * (digitsCount + 1)) / digitsCount);
	const auto padding = Margins(st::introCodeDigitSkip);
	resize(
		padding.left()
			+ digitWidth * digitsCount
			+ st::introCodeDigitSkip * (digitsCount - 1)
			+ padding.right(),
		st::introCodeDigitHeight);
	setNaturalWidth(width());

	for (auto i = 0; i < digitsCount; i++) {
		const auto widget = Ui::CreateChild<CodeDigit>(this);
		widget->setPointerCursor(false);
		widget->setClickedCallback([=] { unfocusAll(_currentIndex = i); });
		widget->resize(digitWidth, st::introCodeDigitHeight);
		widget->moveToLeft(
			padding.left() + (digitWidth + st::introCodeDigitSkip) * i,
			0);
		_digits.emplace_back(widget);
	}
}

void CodeInput::setCode(QString code) {
	using namespace TextUtilities;
	code = code.remove(RegExpDigitsExclude()).mid(0, _digitsCountMax);
	for (int i = 0; i < _digits.size(); i++) {
		if (i >= code.size()) {
			return;
		}
		_digits[i]->setDigit(code.at(i).digitValue());
	}
}

void CodeInput::requestCode() {
	const auto result = collectDigits();
	if (result.size() == _digitsCountMax) {
		_codeCollected.fire_copy(result);
	} else {
		findEmptyAndPerform([&](int i) { _digits[i]->shake(); });
	}
}

rpl::producer<QString> CodeInput::codeCollected() const {
	return _codeCollected.events();
}

void CodeInput::clear() {
	for (const auto &digit : _digits) {
		digit->setDigit(kDigitNone);
	}
	unfocusAll(_currentIndex = 0);
}

void CodeInput::showError() {
	clear();
	for (const auto &digit : _digits) {
		digit->shake();
		digit->setState(CodeDigit::State::Error);
	}
}

void CodeInput::focusInEvent(QFocusEvent *e) {
	unfocusAll(_currentIndex);
}

void CodeInput::focusOutEvent(QFocusEvent *e) {
	unfocusAll(kDigitNone);
}

void CodeInput::paintEvent(QPaintEvent *e) {
}

void CodeInput::keyPressEvent(QKeyEvent *e) {
	const auto key = e->key();
	if (key == Qt::Key_Down || key == Qt::Key_Right || key == Qt::Key_Space) {
		_currentIndex = Circular(_currentIndex + 1, _digits.size());
		unfocusAll(_currentIndex);
	} else if (key == Qt::Key_Up || key == Qt::Key_Left) {
		_currentIndex = Circular(_currentIndex - 1, _digits.size());
		unfocusAll(_currentIndex);
	} else if (key >= Qt::Key_0 && key <= Qt::Key_9) {
		processDigit(int(key - Qt::Key_0));
	} else if (key == Qt::Key_Delete) {
		_digits[_currentIndex]->setDigit(kDigitNone);
	} else if (key == Qt::Key_Backspace) {
		const auto wasDigit = _digits[_currentIndex]->digit();
		_digits[_currentIndex]->setDigit(kDigitNone);
		_currentIndex = std::clamp(_currentIndex - 1, 0, int(_digits.size()));
		if (wasDigit == kDigitNone) {
			_digits[_currentIndex]->setDigit(kDigitNone);
		}
		unfocusAll(_currentIndex);
	} else if (key == Qt::Key_Enter || key == Qt::Key_Return) {
		requestCode();
	} else if (e == QKeySequence::Paste) {
		insertCodeAndSubmit(QGuiApplication::clipboard()->text());
	} else if (key >= Qt::Key_A && key <= Qt::Key_Z) {
		_digits[_currentIndex]->shake();
	} else if (key == Qt::Key_Home || key == Qt::Key_PageUp) {
		unfocusAll(_currentIndex = 0);
	} else if (key == Qt::Key_End || key == Qt::Key_PageDown) {
		unfocusAll(_currentIndex = (_digits.size() - 1));
	}
}

void CodeInput::keyReleaseEvent(QKeyEvent *e) {
	QGuiApplication::inputMethod()->show();
}

void CodeInput::contextMenuEvent(QContextMenuEvent *e) {
	if (_menu) {
		return;
	}
	_menu = base::make_unique_q<Ui::PopupMenu>(this, st::defaultPopupMenu);
	_menu->addAction(tr::lng_mac_menu_paste(tr::now), [=] {
		insertCodeAndSubmit(QGuiApplication::clipboard()->text());
	})->setEnabled(!QGuiApplication::clipboard()->text().isEmpty());
	_menu->popup(QCursor::pos());
}

void CodeInput::insertCodeAndSubmit(const QString &code) {
	if (code.isEmpty()) {
		return;
	}
	setCode(code);
	_currentIndex = _digits.size() - 1;
	findEmptyAndPerform([&](int i) { _currentIndex = i; });
	unfocusAll(_currentIndex);
	if ((_currentIndex == _digits.size() - 1)
		&& _digits[_currentIndex]->digit() != kDigitNone) {
		requestCode();
	}
	accessibilityValueChanged();
}

QString CodeInput::collectDigits() const {
	auto result = QString();
	for (const auto &digit : _digits) {
		if (digit->digit() != kDigitNone) {
			result += QString::number(digit->digit());
		}
	}
	return result;
}

void CodeInput::unfocusAll(int except) {
	for (auto i = 0; i < _digits.size(); i++) {
		const auto focused = (i == except);
		_digits[i]->setState(focused
			? CodeDigit::State::Active
			: CodeDigit::State::Normal);
	}
}

void CodeInput::findEmptyAndPerform(const Fn<void(int)> &callback) {
	for (auto i = 0; i < _digits.size(); i++) {
		if (_digits[i]->digit() == kDigitNone) {
			callback(i);
			break;
		}
	}
}

void CodeInput::inputMethodEvent(QInputMethodEvent *e) {
	const auto text = e->commitString();
	for (const auto &ch : text) {
		if (ch.isDigit()) {
			processDigit(ch.digitValue());
		}
	}
	e->accept();
}

void CodeInput::processDigit(int digit) {
	_digits[_currentIndex]->setDigit(digit);
	_currentIndex = Circular(_currentIndex + 1, _digits.size());
	if (!_currentIndex) {
		const auto result = collectDigits();
		if (result.size() == _digitsCountMax) {
			_codeCollected.fire_copy(result);
			_currentIndex = _digits.size() - 1;
		} else {
			findEmptyAndPerform([&](int i) { _currentIndex = i; });
		}
	}
	unfocusAll(_currentIndex);
}

} // namespace Ui
