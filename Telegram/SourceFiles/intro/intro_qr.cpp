/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "intro/intro_qr.h"

#include "base/unixtime.h"
#include "boxes/abstract_box.h"
#include "core/application.h"
#include "core/core_cloud_password.h"
#include "core/update_checker.h"
#include "data/components/passkeys.h"
#include "data/data_passkey_deserialize.h"
#include "intro/intro_password_check.h"
#include "intro/intro_phone.h"
#include "intro/intro_widget.h"
#include "lang/lang_keys.h"
#include "main/main_account.h"
#include "main/main_app_config.h"
#include "platform/platform_webauthn.h"
#include "qr/qr_generate.h"
#include "ui/boxes/confirm_box.h"
#include "ui/effects/radial_animation.h"
#include "ui/image/image_prepare.h"
#include "ui/text/text_utilities.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/fade_wrap.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/painter.h"

#include "styles/style_intro.h"

// AyraGram includes
#include "ayra/ui/ayra_logo.h"
#include "lang/lang_instance.h"
#include "main/main_domain.h"


namespace Intro {
namespace details {
namespace {

[[nodiscard]] QImage TelegramQrExact(const Qr::Data &data, int pixel) {
	return Qr::Generate(data, pixel, Qt::black);
}

[[nodiscard]] QImage TelegramQr(const Qr::Data &data, int pixel, int max = 0) {
	Expects(data.size > 0);

	if (max > 0 && data.size * pixel > max) {
		pixel = std::max(max / data.size, 1);
	}
	const auto qr = TelegramQrExact(data, pixel * style::DevicePixelRatio());
	auto result = QImage(qr.size(), QImage::Format_ARGB32_Premultiplied);
	result.fill(Qt::white);
	{
		auto p = QPainter(&result);
		p.drawImage(QRect(QPoint(), qr.size()), qr);
	}
	return result;
}

[[nodiscard]] QImage CenterLogoImage() {
	const auto ratio = style::DevicePixelRatio();
	const auto full = st::introQrTileCenter;
	const auto logo = st::introQrTileLogo;
	auto result = QImage(
		QSize(full, full) * ratio,
		QImage::Format_ARGB32_Premultiplied);
	result.fill(Qt::transparent);
	result.setDevicePixelRatio(ratio);
	{
		auto p = QPainter(&result);
		auto hq = PainterHighQualityEnabler(p);
		p.setBrush(Qt::white);
		p.setPen(Qt::NoPen);
		p.drawRoundedRect(QRect(0, 0, full, full), full / 4., full / 4.);
		auto image = AyraAssets::currentAppLogo().scaled(
			QSize(logo, logo) * ratio,
			Qt::KeepAspectRatio,
			Qt::SmoothTransformation);
		image.setDevicePixelRatio(ratio);
		p.drawImage(QPointF((full - logo) / 2., (full - logo) / 2.), image);
	}
	return result;
}

// Painted on the white tile, so it doesn't depend on the theme.
[[nodiscard]] QColor QrWaitingColor() {
	return QColor(0x7a, 0x65, 0xbe);
}

[[nodiscard]] not_null<Ui::RpWidget*> CreateStepBadge(
		not_null<QWidget*> parent,
		int number) {
	const auto result = Ui::CreateChild<Ui::RpWidget>(parent.get());
	result->resize(st::introQrBadgeSize, st::introQrBadgeSize);
	result->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(result);
		auto hq = PainterHighQualityEnabler(p);
		auto bg = st::windowActiveTextFg->c;
		bg.setAlphaF(0.14);
		p.setPen(Qt::NoPen);
		p.setBrush(bg);
		p.drawEllipse(result->rect());
		p.setPen(st::windowActiveTextFg);
		p.setFont(st::introQrBadgeFont);
		p.drawText(result->rect(), QString::number(number), style::al_center);
	}, result->lifetime());
	return result;
}

[[nodiscard]] not_null<Ui::RpWidget*> PrepareQrWidget(
		not_null<QWidget*> parent,
		rpl::producer<QByteArray> codes,
		rpl::producer<bool> active) {
	struct State {
		explicit State(Fn<void()> callback)
		: waiting(callback, st::defaultInfiniteRadialAnimation) {
		}

		QImage previous;
		QImage qr;
		QImage center;
		Ui::Animations::Simple shown;
		Ui::InfiniteRadialAnimation waiting;
	};
	auto qrs = std::move(
		codes
	) | rpl::map([](const QByteArray &code) {
		return Qr::Encode(code, Qr::Redundancy::Quartile);
	});
	auto palettes = rpl::single(rpl::empty) | rpl::then(
		style::PaletteChanged()
	);
	class QrWidget final : public Ui::RpWidget {
	public:
		using RpWidget::RpWidget;

		QAccessible::Role accessibilityRole() override {
			return QAccessible::Role::Graphic;
		}
		QString accessibilityName() override {
			return tr::lng_intro_qr_title(tr::now);
		}

	};
	auto result = Ui::CreateChild<QrWidget>(parent.get());
	const auto state = result->lifetime().make_state<State>(
		[=] { result->update(); });
	state->waiting.start();
	result->resize(st::introQrTile, st::introQrTile);
	rpl::combine(
		std::move(qrs),
		rpl::duplicate(palettes)
	) | rpl::map([](const Qr::Data &code, const auto &) {
		return TelegramQr(code, st::introQrPixel, st::introQrTileCode);
	}) | rpl::on_next([=](QImage &&image) {
		state->previous = std::move(state->qr);
		state->qr = std::move(image);
		state->waiting.stop();
		state->shown.stop();
		state->shown.start(
			[=] { result->update(); },
			0.,
			1.,
			st::fadeWrapDuration);
	}, result->lifetime());
	std::move(
		palettes
	) | rpl::map([] {
		return CenterLogoImage();
	}) | rpl::on_next([=](QImage &&image) {
		state->center = std::move(image);
	}, result->lifetime());
	std::move(
		active
	) | rpl::on_next([=](bool active) {
		if (active) {
			state->previous = QImage();
			state->qr = QImage();
			state->shown.stop();
			state->waiting.start();
		} else {
			state->waiting.stop(anim::type::instant);
		}
		result->update();
	}, result->lifetime());
	result->paintRequest(
	) | rpl::on_next([=](QRect clip) {
		auto p = QPainter(result);
		const auto has = !state->qr.isNull();
		const auto shown = has ? state->shown.value(1.) : 0.;
		const auto usualSize = 41;
		const auto pixel = std::clamp(
			st::introQrTileCode / usualSize,
			1,
			st::introQrPixel);
		const auto size = has
			? (state->qr.size() / style::DevicePixelRatio())
			: QSize(usualSize * pixel, usualSize * pixel);
		const auto qr = QRect(
			(result->width() - size.width()) / 2,
			(result->height() - size.height()) / 2,
			size.width(),
			size.height());
		const auto radius = st::introQrTileRadius;
		const auto skip = st::introQrTileSkip;
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(Qt::white);
		p.drawRoundedRect(
			qr.marginsAdded({ skip, skip, skip, skip }),
			radius,
			radius);
		if (!state->qr.isNull()) {
			if (shown == 1.) {
				state->previous = QImage();
			} else if (!state->previous.isNull()) {
				p.drawImage(qr, state->previous);
			}
			p.setOpacity(shown);
			p.drawImage(qr, state->qr);
			p.setOpacity(1.);
		}
		const auto rect = QRect(
			(result->width() - st::introQrTileCenter) / 2,
			(result->height() - st::introQrTileCenter) / 2,
			st::introQrTileCenter,
			st::introQrTileCenter);
		p.drawImage(rect, state->center);
		if (!anim::Disabled() && state->waiting.animating()) {
			auto hq = PainterHighQualityEnabler(p);
			const auto line = st::radialLine;
			const auto radial = state->waiting.computeState();
			auto pen = QPen(QrWaitingColor());
			pen.setWidth(line);
			pen.setCapStyle(Qt::RoundCap);
			p.setOpacity(radial.shown * (1. - shown));
			p.setPen(pen);
			p.drawArc(
				rect.marginsAdded({ 3 * line, 3 * line, 3 * line, 3 * line }),
				radial.arcFrom,
				radial.arcLength);
			p.setOpacity(1.);
		}
	}, result->lifetime());
	return result;
}

} // namespace

QrWidget::QrWidget(
	QWidget *parent,
	not_null<Main::Account*> account,
	not_null<Data*> data)
: Step(parent, account, data)
, _refreshTimer([=] { refreshCode(); }) {
	setTitleText(rpl::single(QString()));
	setDescriptionText(rpl::single(QString()));
	setErrorCentered(true);

	cancelNearestDcRequest();

	account->mtpUpdates(
	) | rpl::on_next([=](const MTPUpdates &updates) {
		checkForTokenUpdate(updates);
	}, lifetime());

	setupControls();
	account->mtp().mainDcIdValue(
	) | rpl::on_next([=] {
		api().request(base::take(_requestId)).cancel();
		refreshCode();
	}, lifetime());

	account->appConfig().value(
	) | rpl::filter([=] {
		return !_passkey;
	}) | rpl::on_next([=] {
		setupPasskeyLink();
	}, lifetime());
}

QString QrWidget::accessibilityName() {
	return tr::lng_intro_qr_title(tr::now);
}

QString QrWidget::accessibilityDescription() {
	const auto phrases = {
		tr::lng_intro_qr_step1,
		tr::lng_intro_qr_step2,
		tr::lng_intro_qr_step3,
	};
	auto result = QString();
	auto index = 0;
	for (const auto &phrase : phrases) {
		result.append(QString::number(++index)).append(". ").append(phrase(tr::now)).append('\n');
	}
	return result;
}

int QrWidget::errorTop() const {
	return contentTop() + buttonsTop() - st::introQrErrorSkip;
}

void QrWidget::checkForTokenUpdate(const MTPUpdates &updates) {
	updates.match([&](const MTPDupdateShort &data) {
		checkForTokenUpdate(data.vupdate());
	}, [&](const MTPDupdates &data) {
		for (const auto &update : data.vupdates().v) {
			checkForTokenUpdate(update);
		}
	}, [&](const MTPDupdatesCombined &data) {
		for (const auto &update : data.vupdates().v) {
			checkForTokenUpdate(update);
		}
	}, [](const auto &) {});
}

void QrWidget::checkForTokenUpdate(const MTPUpdate &update) {
	update.match([&](const MTPDupdateLoginToken &data) {
		if (_requestId) {
			_forceRefresh = true;
		} else {
			_refreshTimer.cancel();
			refreshCode();
		}
	}, [](const auto &) {});
}

void QrWidget::submit() {
	goNextOrBack<PhoneWidget>();
}

rpl::producer<QString> QrWidget::nextButtonText() const {
	return rpl::single(QString());
}

bool QrWidget::hasBack() const {
	return Core::App().domain().maybeLastOrSomeAuthedAccount();
}

bool QrWidget::stepsShown() const {
	return _steps && (height() >= st::introQrFullMinOuterHeight);
}

int QrWidget::buttonsTop() const {
	return (stepsShown()
		? (st::introQrStepsTop + _steps->height())
		: st::introQrStepsTop) + st::introQrButtonsSkip;
}

int QrWidget::contentHeight() const {
	return buttonsTop() + st::introSecondaryButton.height;
}

void QrWidget::updateControlsGeometry() {
	if (!_skip) {
		return;
	}
	const auto top = contentTop();
	_code->moveToLeft((width() - _code->width()) / 2, top);

	_title->resizeToWidth(st::introQrTitleWidth);
	_title->moveToLeft(
		(width() - _title->width()) / 2,
		top + st::introQrTitleTop);

	_steps->moveToLeft(
		(width() - _steps->width()) / 2,
		top + st::introQrStepsTop);
	if (!animating()) {
		_steps->setVisible(stepsShown());
	}

	const auto full = st::introNextButton.width;
	const auto left = contentLeft();
	const auto y = top + buttonsTop();
	if (_passkey) {
		const auto half = (full - st::introQrButtonsSpace) / 2;
		_skip->setFullWidth(half);
		_passkey->setFullWidth(half);
		_passkey->moveToLeft(left + full - half, y);
	} else {
		_skip->setFullWidth(full);
	}
	_skip->moveToLeft(left, y);

	// The card under this step is painted by the parent.
	parentWidget()->update();
}

void QrWidget::setupControls() {
	_code = PrepareQrWidget(
		this,
		_qrCodes.events(),
		_qrActive.events());

	_title = Ui::CreateChild<Ui::FlatLabel>(
		this,
		tr::ayra_LoginQrTitle(),
		st::introQrTitle);

	_steps = Ui::CreateChild<Ui::VerticalLayout>(this);
	const auto texts = {
		tr::lng_intro_qr_step1,
		tr::lng_intro_qr_step2,
		tr::lng_intro_qr_step3,
	};
	auto labels = std::vector<not_null<Ui::FlatLabel*>>();
	for (const auto &text : texts) {
		const auto label = _steps->add(
			object_ptr<Ui::FlatLabel>(
				_steps,
				text(tr::rich),
				st::introQrStep),
			st::introQrStepMargins);
		labels.push_back(label);
		const auto badge = CreateStepBadge(_steps, int(labels.size()));
		label->positionValue() | rpl::on_next([=](QPoint position) {
			const auto line = st::introQrStep.style.font->height;
			badge->moveToLeft(
				0,
				position.y() + (line - badge->height()) / 2);
		}, badge->lifetime());
	}
	const auto resizeSteps = [=] {
		auto text = 0;
		for (const auto &label : labels) {
			text = std::max(text, label->textMaxWidth());
		}
		_steps->resizeToWidth(std::min(
			st::introQrStepMargins.left() + text,
			st::introNextButton.width));
	};
	resizeSteps();
	Lang::Updated() | rpl::on_next([=] {
		InvokeQueued(this, [=] {
			resizeSteps();
			updateControlsGeometry();
		});
	}, _steps->lifetime());

	_skip = Ui::CreateChild<Ui::RoundButton>(
		this,
		tr::ayra_LoginUsePhone(),
		st::introSecondaryButton);
	SetupSmoothHover(_skip);
	_skip->setClickedCallback([=] { submit(); });

	rpl::combine(
		sizeValue(),
		_steps->heightValue()
	) | rpl::on_next([=] {
		updateControlsGeometry();
	}, _skip->lifetime());
}

void QrWidget::setupPasskeyLink() {
	Expects(!_passkey);

	if (!account().appConfig().settingsDisplayPasskeys()
		|| !Platform::WebAuthn::IsSupported()) {
		return;
	}
	_passkey = Ui::CreateChild<Ui::RoundButton>(
		this,
		tr::ayra_LoginUsePasskey(),
		st::introSecondaryButton);
	SetupSmoothHover(_passkey);
	_passkey->show();
	updateControlsGeometry();

	_passkey->setClickedCallback([=] {
		const auto attempt = [=](
				const ::Data::Passkey::LoginData &loginData) {
			const auto initialDc = _passkeyLoginDc;
			Platform::WebAuthn::Login(loginData, crl::guard(this, [=](
					Platform::WebAuthn::LoginResult result) {
				if (result.userHandle.isEmpty()) {
					using Error = Platform::WebAuthn::Error;
					if (result.error == Error::UnsignedBuild) {
						showError(
							tr::lng_settings_passkeys_unsigned_error());
					}
					return;
				}
				::Data::FinishPasskeyLogin(
					api(),
					initialDc,
					result,
					[=](const MTPauth_Authorization &auth) { done(auth); },
					[=](QString error) {
						_passkeyLoginData = std::nullopt;
						if (error == u"SESSION_PASSWORD_NEEDED"_q) {
							sendCheckPasswordRequest();
						} else {
							showError(rpl::single(error));
						}
					});
			}));
		};
		if (_passkeyLoginData
			&& (crl::now() - _passkeyLoginTime
				< crl::time(_passkeyLoginData->timeout))) {
			attempt(*_passkeyLoginData);
		} else {
			_passkeyLoginData = std::nullopt;
			const auto initedDc = api().instance().mainDcId();
			::Data::InitPasskeyLogin(api(), [=](
				const ::Data::Passkey::LoginData &loginData) {
				_passkeyLoginData = loginData;
				_passkeyLoginTime = crl::now();
				_passkeyLoginDc = initedDc;
				attempt(loginData);
			});
		}
	});
}

void QrWidget::refreshCode() {
	if (_requestId || _stopped) {
		return;
	}
	_requestId = api().request(MTPauth_ExportLoginToken(
		MTP_int(ApiId),
		MTP_string(ApiHash),
		MTP_vector<MTPlong>(0)
	)).done([=](const MTPauth_LoginToken &result) {
		handleTokenResult(result);
	}).fail([=](const MTP::Error &error) {
		showTokenError(error);
	}).send();
}

void QrWidget::handleTokenResult(const MTPauth_LoginToken &result) {
	result.match([&](const MTPDauth_loginToken &data) {
		_requestId = 0;
		showToken(data.vtoken().v);

		if (base::take(_forceRefresh)) {
			refreshCode();
		} else {
			const auto left = data.vexpires().v - base::unixtime::now();
			_refreshTimer.callOnce(std::max(left, 1) * crl::time(1000));
		}
	}, [&](const MTPDauth_loginTokenMigrateTo &data) {
		importTo(data.vdc_id().v, data.vtoken().v);
	}, [&](const MTPDauth_loginTokenSuccess &data) {
		done(data.vauthorization());
	});
}

void QrWidget::showTokenError(const MTP::Error &error) {
	_requestId = 0;
	if (error.type() == u"SESSION_PASSWORD_NEEDED"_q) {
		sendCheckPasswordRequest();
	} else if (base::take(_forceRefresh)) {
		refreshCode();
	} else {
		showError(rpl::single(error.type()));
	}
}

void QrWidget::showToken(const QByteArray &token) {
	const auto encoded = token.toBase64(QByteArray::Base64UrlEncoding);
	_qrCodes.fire_copy("tg://login?token=" + encoded);
}

void QrWidget::importTo(MTP::DcId dcId, const QByteArray &token) {
	Expects(_requestId != 0);

	api().instance().setMainDcId(dcId);
	_requestId = api().request(MTPauth_ImportLoginToken(
		MTP_bytes(token)
	)).done([=](const MTPauth_LoginToken &result) {
		handleTokenResult(result);
	}).fail([=](const MTP::Error &error) {
		showTokenError(error);
	}).toDC(dcId).send();
}

void QrWidget::done(const MTPauth_Authorization &authorization) {
	finish(authorization);
}

void QrWidget::sendCheckPasswordRequest() {
	_requestId = api().request(MTPaccount_GetPassword(
	)).done([=](const MTPaccount_Password &result) {
		result.match([&](const MTPDaccount_password &data) {
			getData()->pwdState = Core::ParseCloudPasswordState(data);
			if (!data.vcurrent_algo() || !data.vsrp_id() || !data.vsrp_B()) {
				LOG(("API Error: No current password received on login."));
				goReplace<QrWidget>(Animate::Forward);
				return;
			} else if (!getData()->pwdState.hasPassword) {
				const auto callback = [=](Fn<void()> &&close) {
					Core::UpdateApplication();
					close();
				};
				Ui::show(Ui::MakeConfirmBox({
					.text = tr::lng_passport_app_out_of_date(),
					.confirmed = callback,
					.confirmText = tr::lng_menu_update(),
				}));
				return;
			}
			goReplace<PasswordCheckWidget>(Animate::Forward);
		});
	}).fail([=](const MTP::Error &error) {
		showTokenError(error);
	}).send();
}

void QrWidget::activate() {
	Step::activate();
	showChildren();
	updateControlsGeometry();

	if (base::take(_stopped)) {
		_qrActive.fire(true);
		refreshCode();
	}
	if (_skip) {
		_skip->setFocus(Qt::OtherFocusReason);
	}
}

void QrWidget::finished() {
	Step::finished();
	_stopped = true;
	_forceRefresh = false;
	_qrActive.fire(false);
	hideError();
	_refreshTimer.cancel();
	apiClear();
	cancelled();
}

void QrWidget::cancelled() {
	api().request(base::take(_requestId)).cancel();
}

} // namespace details
} // namespace Intro
