/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/countryinput.h"

#include "countries/countries_instance.h"
#include "lang/lang_keys.h"
#include "ui/boxes/country_select_box.h"
#include "ui/effects/ripple_animation.h"
#include "ui/widgets/multi_select.h"
#include "ui/widgets/scroll_area.h"
#include "ui/painter.h"
#include "window/window_session_controller.h"

#include "styles/style_intro.h"
#include "styles/style_widgets.h"

CountryInput::CountryInput(
	QWidget *parent,
	std::shared_ptr<Ui::Show> show,
	const style::InputField &st)
: RpWidget(parent)
, _show(show)
, _st(st)
, _text(tr::lng_country_code(tr::now)) {
	resize(_st.width, _st.heightMin);
	setFocusPolicy(Qt::StrongFocus);
}

void CountryInput::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	{
		auto hq = PainterHighQualityEnabler(p);
		const auto border = float64(_st.border);
		const auto half = border / 2.;
		const auto radius = _st.borderRadius - half;
		auto pen = QPen(anim::color(
			_st.borderFg,
			_st.borderFgActive,
			_borderAnimation.value(_borderShown ? 1. : 0.)));
		pen.setWidthF(border);
		p.setPen(pen);
		p.setBrush(_st.textBg);
		p.drawRoundedRect(
			QRectF(rect()).marginsRemoved({ half, half, half, half }),
			radius,
			radius);
	}

	const auto &icon = st::introCountryIcon;
	icon.paint(
		p,
		width() - icon.width() - st::introCountryIconSkip,
		(height() - icon.height()) / 2,
		width());

	const auto progress = _changeAnimation.value(1.);
	const auto shift = float64(st::introCountryChangeShift);
	if (progress < 1.) {
		p.setRenderHint(QPainter::SmoothPixmapTransform);
		p.setOpacity(1. - progress);
		p.translate(0., -shift * progress);
		paintContent(p, _contentWas);
		p.translate(0., shift * progress);
		p.setOpacity(progress);
		p.translate(0., shift * (1. - progress));
	}
	paintContent(p, _content);
}

void CountryInput::paintContent(QPainter &p, const Content &content) const {
	auto inner = rect().marginsRemoved(_st.textMargins);
	if (!content.flag.isNull()) {
		const auto size = st::introCountryFlagSize;
		p.drawImage(inner.x(), (height() - size) / 2, content.flag);
		inner.setLeft(inner.x() + size + st::introCountryFlagSkip);
	}
	p.setFont(_st.style.font);
	p.setPen(_st.textFg);
	p.drawText(
		inner,
		_st.style.font->elided(content.text, inner.width()),
		_st.textAlign);
}

void CountryInput::setActive(bool active) {
	if (_active == active) {
		return;
	}
	_active = active;
	setCursor(_active ? style::cur_pointer : style::cur_default);
	updateBorder();
}

void CountryInput::updateBorder() {
	const auto shown = _active || hasFocus();
	if (_borderShown == shown) {
		return;
	}
	_borderShown = shown;
	_borderAnimation.start(
		[=] { update(); },
		shown ? 0. : 1.,
		shown ? 1. : 0.,
		st::introHoverDuration);
}

void CountryInput::focusInEvent(QFocusEvent *e) {
	RpWidget::focusInEvent(e);
	updateBorder();
}

void CountryInput::focusOutEvent(QFocusEvent *e) {
	RpWidget::focusOutEvent(e);
	updateBorder();
}

void CountryInput::mouseMoveEvent(QMouseEvent *e) {
	setActive(rect().contains(e->pos()));
}

void CountryInput::mousePressEvent(QMouseEvent *e) {
	mouseMoveEvent(e);
	if (_active) {
		auto object = Box<Ui::CountrySelectBox>();
		const auto box = base::make_weak(object.data());
		_show->showBox(std::move(object), Ui::LayerOption::CloseOther);
		box->entryChosen(
		) | rpl::on_next([=](
				const Ui::CountrySelectBox::Entry &entry) {
			if (box) {
				box->closeBox();
			}

			const auto &list = Countries::Instance().list();
			const auto infoIt = ranges::find(
				list,
				entry.iso2,
				&Countries::Info::iso2);
			if (infoIt == end(list)) {
				return;
			}
			const auto info = *infoIt;
			const auto it = ranges::find(
				info.codes,
				entry.code,
				&Countries::CallingCodeInfo::callingCode);
			if (it != end(info.codes)) {
				chooseCountry(
					&info,
					std::distance(begin(info.codes), it));
			}
		}, lifetime());
	}
}

void CountryInput::keyPressEvent(QKeyEvent* e) {
	if (e->key() == Qt::Key_Enter || e->key() == Qt::Key_Return || e->key() == Qt::Key_Space) {
		auto object = Box<Ui::CountrySelectBox>();
		const auto box = base::make_weak(object.data());
		_show->showBox(std::move(object), Ui::LayerOption::CloseOther);
		box->entryChosen(
		) | rpl::on_next([=](
			const Ui::CountrySelectBox::Entry& entry) {
				if (box) {
					box->closeBox();
				}

				const auto& list = Countries::Instance().list();
				const auto infoIt = ranges::find(
					list,
					entry.iso2,
					&Countries::Info::iso2);
				if (infoIt == end(list)) {
					return;
				}
				const auto info = *infoIt;
				const auto it = ranges::find(
					info.codes,
					entry.code,
					&Countries::CallingCodeInfo::callingCode);
				if (it != end(info.codes)) {
					chooseCountry(
						&info,
						std::distance(begin(info.codes), it));
				}
			}, lifetime());
	} else {
		RpWidget::keyPressEvent(e);
	}
}

void CountryInput::enterEventHook(QEnterEvent *e) {
	setMouseTracking(true);
}

void CountryInput::leaveEventHook(QEvent *e) {
	setMouseTracking(false);
	setActive(false);
}

void CountryInput::onChooseCode(const QString &code) {
	_show->hideLayer();
	_chosenIso = QString();
	if (code.length()) {
		const auto &byCode = Countries::Instance().byCode();
		const auto i = byCode.constFind(code);
		if (i != byCode.cend()) {
			const auto info = *i;
			_chosenIso = info->iso2;
			setText(info->name);
		} else {
			setText(tr::lng_bad_country_code(tr::now));
		}
	} else {
		setText(tr::lng_country_code(tr::now));
	}
	update();
}

bool CountryInput::chooseCountry(const QString &iso) {
	const auto &byISO2 = Countries::Instance().byISO2();
	const auto i = byISO2.constFind(iso);
	const auto info = (i != byISO2.cend()) ? (*i) : nullptr;

	_chosenIso = QString();
	if (info) {
		chooseCountry(info, 0);
		return true;
	}
	return false;
}

void CountryInput::chooseCountry(
		not_null<const Countries::Info*> info,
		int codeIndex) {
	_chosenIso = info->iso2;
	setText(info->name);
	_codeChanged.fire_copy(info->codes[codeIndex].callingCode);
	update();
}

rpl::producer<QString> CountryInput::codeChanged() const {
	return _codeChanged.events();
}

void CountryInput::setText(const QString &newText) {
	_text = newText;
	auto now = Content{
		.text = newText,
		.flag = Ui::CountryFlagImage(_chosenIso, st::introCountryFlagSize),
	};
	if (_content.text == now.text) {
		_content = std::move(now);
	} else {
		_contentWas = std::exchange(_content, std::move(now));
		if (isVisible()) {
			_changeAnimation.stop();
			_changeAnimation.start(
				[=] { update(); },
				0.,
				1.,
				st::introHoverDuration,
				anim::easeOutCubic);
		}
	}
	accessibilityNameChanged();
}
