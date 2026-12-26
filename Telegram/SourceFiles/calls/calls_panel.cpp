/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "calls/calls_panel.h"

#include "ayra/ayra_features.h"
#include "apiwrap.h"
#include "base/platform/base_platform_info.h"
#include "base/event_filter.h"
#include "base/power_save_blocker.h"
#include "boxes/peers/replace_boost_box.h" // CreateUserpicsWithMoreBadge
#include "calls/group/calls_group_common.h"
#include "calls/group/calls_group_invite_controller.h"
#include "calls/ui/calls_device_menu.h"
#include "calls/calls_emoji_fingerprint.h"
#include "calls/calls_instance.h"
#include "calls/calls_rate_call.h"
#include "calls/calls_signal_bars.h"
#include "calls/calls_userpic.h"
#include "calls/calls_video_bubble.h"
#include "calls/calls_video_incoming.h"
#include "calls/calls_window.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "data/data_changes.h"
#include "data/data_cloud_file.h"
#include "data/data_file_origin.h"
#include "data/data_photo.h"
#include "data/data_photo_media.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "lang/lang_keys.h"
#include "main/session/session_show.h"
#include "main/main_session.h"
#include "media/streaming/media_streaming_utility.h"
#include "platform/platform_specific.h"
#include "ui/controls/call_button.h"
#include "ui/effects/animation_value.h"
#include "ui/power_saving.h"
#include "ui/controls/menu_volume_item.h"
#include "ui/gl/gl_shader.h"
#include "ui/gl/gl_surface.h"
#include "ui/image/image.h"
#include "ui/layers/generic_box.h"
#include "ui/layers/layer_manager.h"
#include "ui/platform/ui_platform_utility.h"
#include "ui/platform/ui_platform_window_title.h"
#include "ui/text/format_values.h"
#include "ui/toast/toast.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/popup_menu.h"
#include "ui/widgets/rp_window.h"
#include "ui/widgets/shadow.h"
#include "ui/widgets/tooltip.h"
#include "ui/wrap/fade_wrap.h"
#include "ui/wrap/padding_wrap.h"
#include "ui/emoji_config.h"
#include "ui/empty_userpic.h"
#include "ui/integration.h"
#include "ui/painter.h"
#include "ui/rect.h"
#include "webrtc/webrtc_create_adm.h"
#include "webrtc/webrtc_environment.h"
#include "webrtc/webrtc_video_track.h"
#include "window/main_window.h"
#include "window/window_controller.h"
#include "window/window_unlock_passcode_box.h"

#include "styles/style_calls.h"
#include "styles/style_chat_helpers.h"

#include <QtWidgets/QApplication>
#include <QtGui/QWindow>
#include <QtCore/QTimer>
#include <QtSvg/QSvgRenderer>

// AyraGram includes
#include "ayra/ui/ayra_call.h"

namespace Calls {
namespace {

constexpr auto kLiveEach = crl::time(24);
constexpr auto kBackdropEach = crl::time(120);

[[nodiscard]] int S(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] int ButtonSize() {
	return S(56);
}

[[nodiscard]] int DockHeight() {
	return S(76);
}

constexpr auto kHideControlsTimeout = 5 * crl::time(1000);
constexpr auto kHideControlsQuickTimeout = 2 * crl::time(1000);
constexpr auto kNameFadeDuration = crl::time(70);

[[nodiscard]] QByteArray BatterySvg(
		const QSize &s,
		const QColor &c) {
	const auto color = u"rgb(%1,%2,%3)"_q
		.arg(c.red())
		.arg(c.green())
		.arg(c.blue())
		.toUtf8();
	const auto width = QString::number(s.width()).toUtf8();
	const auto height = QString::number(s.height()).toUtf8();
	return R"(
<svg width=")" + width + R"(" height=")" + height
	+ R"(" viewBox="0 0 )" + width + R"( )" + height + R"(" fill="none">
	<rect x="1.33598" y="0.5" width="24" height="12" rx="4" stroke=")" + color + R"("/>
	<path
		d="M26.836 4.66666V8.66666C27.6407 8.32788 28.164 7.53979 28.164 6.66666C28.164 5.79352 27.6407 5.00543 26.836 4.66666Z"
		fill=")" + color + R"("/>
	<path
		d="M 5.5 3.5 H 5.5 A 0.5 0.5 0 0 1 6 4 V 9 A 0.5 0.5 0 0 1 5.5 9.5 H 5.5 A 0.5 0.5 0 0 1 5 9 V 4 A 0.5 0.5 0 0 1 5.5 3.5 Z M 5 4 V 9 A 0.5 0.5 0 0 0 5.5 9.5 H 5.5 A 0.5 0.5 0 0 0 6 9 V 4 A 0.5 0.5 0 0 0 5.5 3.5 H 5.5 A 0.5 0.5 0 0 0 5 4 Z"
		transform="matrix(1, 0, 0, 1, 0, 0)" + ")\" stroke=\"" + color + R"("/>
</svg>)";
}

} // namespace

Panel::Panel(not_null<Call*> call)
: _call(call)
, _user(call->user())
, _window(std::make_shared<Window>())
, _bodySt(&st::callBodyLayout)
, _answerHangupRedial(
	std::in_place,
	widget(),
	st::callAnswer,
	&st::callHangup)
, _decline(
	std::in_place,
	widget(),
	object_ptr<Ui::CallButton>(widget(), st::callHangup))
, _cancel(
	std::in_place,
	widget(),
	object_ptr<Ui::CallButton>(widget(), st::callCancel))
, _screencast(
	std::in_place,
	widget(),
	object_ptr<Ui::CallButton>(
		widget(),
		st::callScreencastOn,
		&st::callScreencastOff))
, _camera(std::in_place, widget(), st::callCameraMute, &st::callCameraUnmute)
, _mute(
	std::in_place,
	widget(),
	object_ptr<Ui::CallButton>(
		widget(),
		st::callMicrophoneMute,
		&st::callMicrophoneUnmute))
, _addPeople(
	std::in_place,
	widget(),
	object_ptr<Ui::CallButton>(widget(), st::callAddPeople))
, _name(std::in_place, widget(), st::callName)
, _status(std::in_place, widget(), st::callStatus)
, _hideControlsTimer([=] { requestControlsHidden(true); })
, _controlsShownForceTimer([=] { controlsShownForce(false); }) {
	_decline->setDuration(st::callPanelDuration);
	_decline->entity()->setText(tr::lng_call_decline());
	_decline->entity()->setAccessibleName(tr::lng_call_decline(tr::now));
	_cancel->setDuration(st::callPanelDuration);
	_cancel->entity()->setText(tr::lng_call_cancel());
	_cancel->entity()->setAccessibleName(tr::lng_call_cancel(tr::now));
	_screencast->setDuration(st::callPanelDuration);
	_screencast->entity()->setAccessibleName(tr::lng_call_screencast(tr::now));
	_addPeople->setDuration(st::callPanelDuration);
	_addPeople->entity()->setText(tr::lng_call_add_people());
	_addPeople->entity()->setAccessibleName(tr::lng_call_add_people(tr::now));
	_camera->setAccessibleName(tr::lng_call_start_video(tr::now));
	_mute->entity()->setAccessibleName(tr::lng_call_mute_audio(tr::now));

	initWindow();
	initWidget();
	initControls();
	initConferenceInvite();
	initLayout();
	initMediaDeviceToggles();
	setupLook();
	showAndActivate();
}

Panel::~Panel() = default;

bool Panel::isVisible() const {
	return window()->isVisible()
		&& !(window()->windowState() & Qt::WindowMinimized);
}

bool Panel::isActive() const {
	return window()->isActiveWindow() && isVisible();
}

QRect Panel::panelGeometry() const {
	const auto saved = Core::App().settings().callPanelPosition();
	const auto adjusted = Core::AdjustToScale(saved, u"Call"_q);
	const auto center = Core::App().getPointForCallPanelCenter();
	const auto simple = QRect(0, 0, st::callWidth, st::callHeight);
	const auto initial = simple.translated(center - simple.center());
	const auto initialPosition = Core::WindowPosition{
		.moncrc = 0,
		.scale = cScale(),
		.x = initial.x(),
		.y = initial.y(),
		.w = initial.width(),
		.h = initial.height(),
	};
	return ::Window::CountInitialGeometry(
		window(),
		adjusted,
		initialPosition,
		{ st::callWidthMin, st::callHeightMin },
		u"Call"_q);
}

ConferencePanelMigration Panel::migrationInfo() const {
	return ConferencePanelMigration{ .window = _window };
}

std::shared_ptr<Main::SessionShow> Panel::sessionShow() {
	return Main::MakeSessionShow(uiShow(), &_user->session());
}

std::shared_ptr<Ui::Show> Panel::uiShow() {
	return _window->uiShow();
}

void Panel::showAndActivate() {
	if (window()->isHidden()) {
		window()->show();
	}
	const auto state = window()->windowState();
	if (state & Qt::WindowMinimized) {
		window()->setWindowState(state & ~Qt::WindowMinimized);
	}
	window()->raise();
	window()->activateWindow();
	window()->setFocus();
}

void Panel::minimize() {
	window()->setWindowState(window()->windowState() | Qt::WindowMinimized);
}

void Panel::toggleFullScreen() {
	toggleFullScreen(!window()->isFullScreen());
}

void Panel::replaceCall(not_null<Call*> call) {
	reinitWithCall(call);
	updateControlsGeometry();
}

void Panel::savePanelGeometry() {
	if (!window()->windowHandle()) {
		return;
	}
	const auto state = window()->windowHandle()->windowState();
	if (state == Qt::WindowMinimized) {
		return;
	}
	const auto &savedPosition = Core::App().settings().callPanelPosition();
	auto realPosition = savedPosition;
	if (state == Qt::WindowMaximized) {
		realPosition.maximized = 1;
		realPosition.moncrc = 0;
	} else {
		auto r = window()->body()->mapToGlobal(window()->body()->rect());
		realPosition.x = r.x();
		realPosition.y = r.y();
		realPosition.w = r.width();
		realPosition.h = r.height();
		realPosition.scale = cScale();
		realPosition.maximized = 0;
		realPosition.moncrc = 0;
	}
	realPosition = ::Window::PositionWithScreen(
		realPosition,
		window(),
		{ st::callWidthMin, st::callHeightMin },
		u"Call"_q);
	if (realPosition.w >= st::callWidthMin
		&& realPosition.h >= st::callHeightMin
		&& realPosition != savedPosition) {
		Core::App().settings().setCallPanelPosition(realPosition);
		Core::App().saveSettingsDelayed();
	}
}

void Panel::initWindow() {
	window()->setAttribute(Qt::WA_OpaquePaintEvent);
	window()->setAttribute(Qt::WA_NoSystemBackground);
	window()->setTitle(_user->name());
	window()->setTitleStyle(st::callTitle);

	base::install_event_filter(window().get(), [=](not_null<QEvent*> e) {
		if (e->type() == QEvent::Close && handleClose()) {
			e->ignore();
			return base::EventFilterResult::Cancel;
		} else if (e->type() == QEvent::KeyPress) {
			if ((static_cast<QKeyEvent*>(e.get())->key() == Qt::Key_Escape)
				&& window()->isFullScreen()) {
				window()->showNormal();
			}
		} else if (e->type() == QEvent::WindowStateChange) {
			const auto state = window()->windowState();
			_fullScreenOrMaximized = (state & Qt::WindowFullScreen)
				|| (state & Qt::WindowMaximized);
		} else if (e->type() == QEvent::Enter) {
			_mouseInside = true;
			Ui::Integration::Instance().registerLeaveSubscription(
				window().get());
			if (!_fullScreenOrMaximized.current()) {
				requestControlsHidden(false);
				_hideControlsTimer.cancel();
			}
		} else if (e->type() == QEvent::Leave) {
			_mouseInside = false;
			Ui::Integration::Instance().unregisterLeaveSubscription(
				window().get());
			if (!_fullScreenOrMaximized.current()) {
				_hideControlsTimer.callOnce(kHideControlsQuickTimeout);
			}
		}
		return base::EventFilterResult::Continue;
	}, lifetime());

	const auto guard = base::make_weak(this);
	window()->setBodyTitleArea([=](QPoint widgetPoint) {
		using Flag = Ui::WindowTitleHitTestFlag;
		if (!guard
			|| !widget()->rect().contains(widgetPoint)
			|| _window->controlsHasHitTest(widgetPoint)) {
			return Flag::None | Flag(0);
		}
		const auto contains = [&](QWidget *widget) {
			return widget
				&& !widget->isHidden()
				&& widget->geometry().contains(widgetPoint);
		};
		const auto inControls = (_fingerprint
			&& _fingerprint->geometry().contains(widgetPoint))
			|| pinOnTopRect().contains(widgetPoint)
			|| contains(_dock.get())
			|| contains(_slide.get())
			|| contains(_camera.get())
			|| contains(_mute.get())
			|| (_rateCall && _rateCall->geometry().contains(widgetPoint))
			|| (_rateClose && _rateClose->geometry().contains(widgetPoint))
			|| (!_outgoingPreviewInBody
				&& _outgoingVideoBubble->geometry().contains(widgetPoint));
		if (inControls) {
			return Flag::None | Flag(0);
		}
		const auto shown = _window->topShownLayer();
		return (!shown || !shown->geometry().contains(widgetPoint))
			? (Flag::Move | Flag::Menu | Flag::FullScreen)
			: Flag::None;
	});

	_window->maximizeRequests() | rpl::on_next([=](bool maximized) {
		toggleFullScreen(maximized);
	}, lifetime());

	_window->controlsLayoutChanges(
	) | rpl::on_next([=] {
		// _pinOnTop geometry depends on _controls arrangement.
		crl::on_main(this, [=] { updateControlsGeometry(); });
	}, lifetime());
	// Don't do that, it looks awful :(
//#ifdef Q_OS_WIN
//	// On Windows we replace snap-to-top maximizing with fullscreen.
//	//
//	// We have to switch first to showNormal, so that showFullScreen
//	// will remember correct normal window geometry and next showNormal
//	// will show it instead of a moving maximized window.
//	//
//	// We have to do it in InvokeQueued, otherwise it still captures
//	// the maximized window geometry and saves it.
//	//
//	// I couldn't find a less glitchy way to do that *sigh*.
//	const auto object = window()->windowHandle();
//	const auto signal = &QWindow::windowStateChanged;
//	QObject::connect(object, signal, [=](Qt::WindowState state) {
//		if (state == Qt::WindowMaximized) {
//			InvokeQueued(object, [=] {
//				window()->showNormal();
//				InvokeQueued(object, [=] {
//					window()->showFullScreen();
//				});
//			});
//		}
//	});
//#endif // Q_OS_WIN
}

void Panel::initWidget() {
	widget()->setMouseTracking(true);

	widget()->paintRequest(
	) | rpl::on_next([=](QRect clip) {
		paint(clip);
	}, lifetime());

	widget()->sizeValue(
	) | rpl::skip(1) | rpl::on_next([=] {
		updateControlsGeometry();
	}, lifetime());
}

void Panel::initControls() {
	if (!Platform::IsWayland()) {
		createPinOnTop();
	}

	for (const auto &button : bottomButtons()) {
		setupButtonTooltip(button);
	}

	_mute->entity()->setClickedCallback([=] {
		if (_call) {
			_call->setMuted(!_call->muted());
		}
	});
	_screencast->entity()->setClickedCallback([=] {
		const auto env = &Core::App().mediaDevices();
		if (!_call) {
			return;
		} else if (!env->desktopCaptureAllowed()) {
			if (auto box = Group::ScreenSharingPrivacyRequestBox()) {
				uiShow()->showBox(std::move(box));
			}
		} else if (const auto source = env->uniqueDesktopCaptureSource()) {
			if (!chooseSourceActiveDeviceId().isEmpty()) {
				chooseSourceStop();
			} else if (chooseSourceWithAudioSupported()) {
				const auto sourceId = *source;
				Group::ShowUniqueCaptureOptions(
					uiShow(),
					crl::guard(this, [=](bool audio) {
						chooseSourceAccepted(sourceId, audio);
					}));
			} else {
				chooseSourceAccepted(*source, false);
			}
		} else {
			Group::Ui::DesktopCapture::ChooseSource(this);
		}
	});
	_camera->setClickedCallback([=] {
		if (!_call) {
			return;
		}
		_call->toggleCameraSharing(!_call->isSharingCamera());
	});
	_addPeople->entity()->setClickedCallback([=] { addPeople(); });

	_updateDurationTimer.setCallback([this] {
		if (_call) {
			updateStatusText(_call->state());
		}
	});
	_answerHangupRedial->setClickedCallback([this] {
		if (!_call) {
			return;
		}
		auto state = _call->state();
		if (state == State::Busy) {
			_call->redial();
		} else if (_call->isIncomingWaiting()) {
			_call->answer();
		} else if (state == State::WaitingUserConfirmation) {
			_startOutgoingRequests.fire(false);
		} else {
			_call->hangup();
		}
	});
	auto hangupCallback = [this] {
		if (_call) {
			_call->hangup();
		}
	};
	_decline->entity()->setClickedCallback(hangupCallback);
	_cancel->entity()->setClickedCallback(hangupCallback);

	reinitWithCall(_call);

	_decline->finishAnimating();
	_cancel->finishAnimating();
	_screencast->finishAnimating();
}

void Panel::addPeople() {
	if (::Window::ShowUnlockPasscodeBox(
			uiShow(),
			Group::DarkUnlockPasscodeBoxStyle(),
			crl::guard(this, [=] { addPeople(); }))) {
		return;
	}
	if (!_call || _call->state() != Call::State::Established) {
		uiShow()->showToast(tr::lng_call_error_add_not_started(tr::now));
		return;
	}
	const auto call = _call;
	const auto creating = std::make_shared<bool>();
	const auto create = [=](std::vector<InviteRequest> users) {
		if (*creating) {
			return;
		}
		*creating = true;
		const auto sharingLink = users.empty();
		Core::App().calls().startOrJoinConferenceCall({
			.show = sessionShow(),
			.invite = std::move(users),
			.sharingLink = sharingLink,
			.migrating = true,
			.muted = call->muted(),
			.videoCapture = (call->isSharingVideo()
				? call->peekVideoCapture()
				: nullptr),
			.videoCaptureScreenId = call->screenSharingDeviceId(),
		});
	};
	const auto invite = crl::guard(call, [=](
			std::vector<InviteRequest> users) {
		create(std::move(users));
	});
	const auto share = crl::guard(call, [=] {
		create({});
	});
	uiShow()->showBox(Group::PrepareInviteBox(call, invite, share));
}

void Panel::initConferenceInvite() {
	const auto &participants = _call->conferenceParticipants();
	const auto count = int(participants.size());
	if (count < 2) {
		return;
	}
	_conferenceParticipants = base::make_unique_q<Ui::RpWidget>(widget());
	_conferenceParticipants->show();
	const auto raw = _conferenceParticipants.get();

	auto peers = std::vector<not_null<PeerData*>>();
	for (const auto &peer : participants) {
		if (peer == _user && count > 3) {
			continue;
		}
		peers.push_back(peer);
		if (peers.size() == 3) {
			break;
		}
	}

	const auto userpics = CreateUserpicsWithMoreBadge(
		raw,
		rpl::single(peers),
		st::confcallInviteUserpics,
		peers.size()).release();

	const auto label = Ui::CreateChild<Ui::FlatLabel>(
		raw,
		tr::lng_group_call_members(tr::now, lt_count, count),
		st::confcallInviteParticipants);
	const auto padding = st::confcallInviteParticipantsPadding;
	const auto add = padding.bottom();
	const auto width = add
		+ userpics->width()
		+ padding.left()
		+ label->width()
		+ padding.right();
	const auto height = add + userpics->height() + add;

	_status->geometryValue() | rpl::on_next([=] {
		const auto top = _bodyTop + _bodySt->participantsTop;
		const auto left = (widget()->width() - width) / 2;
		raw->setGeometry(left, top, width, height);
		userpics->move(add, add);
		label->move(add + userpics->width() + padding.left(), padding.top());
	}, raw->lifetime());

	raw->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(raw);
		auto hq = PainterHighQualityEnabler(p);
		const auto radius = raw->height() / 2.;

		p.setPen(Qt::NoPen);
		p.setBrush(st::confcallInviteUserpicsBg);
		p.drawRoundedRect(raw->rect(), radius, radius);
	}, raw->lifetime());
}

void Panel::setIncomingSize(QSize size) {
	if (_incomingFrameSize == size) {
		return;
	}
	_incomingFrameSize = size;
	refreshIncomingGeometry();
	showControls();
}

QWidget *Panel::chooseSourceParent() {
	return window().get();
}

QString Panel::chooseSourceActiveDeviceId() {
	return _call->screenSharingDeviceId();
}

bool Panel::chooseSourceActiveWithAudio() {
	return _call->screenSharingWithAudio();
}

bool Panel::chooseSourceWithAudioSupported() {
	return Webrtc::LoopbackAudioCaptureSupported();
}

rpl::lifetime &Panel::chooseSourceInstanceLifetime() {
	return lifetime();
}

rpl::producer<bool> Panel::startOutgoingRequests() const {
	return _startOutgoingRequests.events(
	) | rpl::filter([=] {
		return _call && (_call->state() == State::WaitingUserConfirmation);
	});
}

void Panel::chooseSourceAccepted(
		const QString &deviceId,
		bool withAudio) {
	_call->toggleScreenSharing(deviceId, withAudio);
}

void Panel::chooseSourceStop() {
	_call->toggleScreenSharing(std::nullopt);
}

void Panel::refreshIncomingGeometry() {
	Expects(_call != nullptr);
	Expects(_incoming != nullptr);

	if (_incomingFrameSize.isEmpty()) {
		_incoming->widget()->hide();
		return;
	}
	const auto to = widget()->size();
	const auto use = ::Media::Streaming::DecideFrameResize(
		to,
		_incomingFrameSize
	).result;
	const auto pos = QPoint(
		(to.width() - use.width()) / 2,
		(to.height() - use.height()) / 2);
	_incoming->widget()->setGeometry(QRect(pos, use));
	_incoming->widget()->show();
}

void Panel::reinitWithCall(Call *call) {
	_callLifetime.destroy();
	_rateNameFade.stop();
	_rateCall = nullptr;
	_rateClose = nullptr;
	_rateNameSwapped = false;
	_endedDuration = 0;
	_rateEndedIconPosition = QPoint();
	_name->setOpacity(1.);
	_bodySt = _outgoingPreviewInBody
		? &st::callBodyWithPreview
		: &st::callBodyLayout;
	_call = call;
	const auto guard = gsl::finally([&] {
		updateControlsShown();
	});
	if (!_call) {
		_fingerprint = nullptr;
		_incoming = nullptr;
		_outgoingVideoBubble = nullptr;
		return;
	}

	_user = _call->user();

	_background = std::make_unique<Ayra::CallBackdrop>(_user, [=] {
		// It may come from the constructor.
		crl::on_main(this, [=] {
			refreshLook();
			widget()->update();
		});
	});

	_call->confereceSupportedValue(
	) | rpl::on_next([=](bool supported) {
		_conferenceSupported = supported;
		refreshButtonsShown();
	}, _callLifetime);

	auto remoteMuted = _call->remoteAudioStateValue(
	) | rpl::map(rpl::mappers::_1 == Call::RemoteAudioState::Muted);
	rpl::duplicate(
		remoteMuted
	) | rpl::on_next([=](bool muted) {
		if (muted) {
			createRemoteAudioMute();
		} else {
			_remoteAudioMute = nullptr;
			showRemoteLowBattery();
		}
	}, _callLifetime);
	_call->remoteBatteryStateValue(
	) | rpl::on_next([=](Call::RemoteBatteryState state) {
		if (state == Call::RemoteBatteryState::Low) {
			createRemoteLowBattery();
		} else {
			_remoteLowBattery = nullptr;
		}
	}, _callLifetime);
	_userpic = std::make_unique<Userpic>(
		widget(),
		_user,
		std::move(remoteMuted));
	_outgoingVideoBubble = std::make_unique<VideoBubble>(
		widget(),
		_call->videoOutgoing());
	_incoming = std::make_unique<Incoming>(
		widget(),
		_call->videoIncoming(),
		_window->backend());
	_incoming->widget()->hide();

	_incoming->rp()->shownValue() | rpl::on_next([=] {
		updateControlsShown();
	}, _incoming->rp()->lifetime());

	_hideControlsFilter = nullptr;
	_fullScreenOrMaximized.value(
	) | rpl::on_next([=](bool fullScreenOrMaximized) {
		if (fullScreenOrMaximized) {
			class Filter final : public QObject {
			public:
				explicit Filter(Fn<void(QObject*)> moved) : _moved(moved) {
					qApp->installEventFilter(this);
				}

				bool eventFilter(QObject *watched, QEvent *event) {
					if (event->type() == QEvent::MouseMove) {
						_moved(watched);
					}
					return false;
				}

			private:
				Fn<void(QObject*)> _moved;

			};
			_hideControlsFilter.reset(new Filter([=](QObject *what) {
				_mouseInside = true;
				if (what->isWidgetType()
					&& window()->isAncestorOf(static_cast<QWidget*>(what))) {
					_hideControlsTimer.callOnce(kHideControlsTimeout);
					requestControlsHidden(false);
					updateControlsShown();
				}
			}));
			_hideControlsTimer.callOnce(kHideControlsTimeout);
		} else {
			_hideControlsFilter = nullptr;
			_hideControlsTimer.cancel();
			if (_mouseInside) {
				requestControlsHidden(false);
				updateControlsShown();
			}
		}
	}, _incoming->rp()->lifetime());

	_call->mutedValue(
	) | rpl::on_next([=](bool mute) {
		_mute->entity()->setProgress(mute ? 1. : 0.);
		_mute->entity()->setText(mute
			? tr::lng_call_unmute_audio()
			: tr::lng_call_mute_audio());
		_mute->entity()->setAccessibleName(mute
			? tr::lng_call_unmute_audio(tr::now)
			: tr::lng_call_mute_audio(tr::now));
	}, _callLifetime);

	_call->videoOutgoing()->stateValue(
	) | rpl::on_next([=] {
		{
			const auto active = _call->isSharingCamera();
			_camera->setProgress(active ? 0. : 1.);
			_camera->setText(active
				? tr::lng_call_stop_video()
				: tr::lng_call_start_video());
			_camera->setAccessibleName(active
				? tr::lng_call_stop_video(tr::now)
				: tr::lng_call_start_video(tr::now));
		}
		{
			const auto active = _call->isSharingScreen();
			_screencast->entity()->setProgress(active ? 0. : 1.);
			_screencast->entity()->setText(tr::lng_call_screencast());
			_outgoingVideoBubble->setMirrored(!active);
		}
	}, _callLifetime);

	_call->stateValue(
	) | rpl::on_next([=](State state) {
		stateChanged(state);
	}, _callLifetime);

	_call->videoIncoming()->renderNextFrame(
	) | rpl::on_next([=] {
		const auto track = _call->videoIncoming();
		setIncomingSize(track->state() == Webrtc::VideoState::Active
			? track->frameSize()
			: QSize());
		if (_incoming->widget()->isHidden()) {
			return;
		}
		const auto incoming = incomingFrameGeometry();
		const auto outgoing = outgoingFrameGeometry();
		_incoming->widget()->update();
		if (incoming.intersects(outgoing)) {
			widget()->update(outgoing);
		}
	}, _callLifetime);

	_call->videoIncoming()->stateValue(
	) | rpl::on_next([=](Webrtc::VideoState state) {
		setIncomingSize((state == Webrtc::VideoState::Active)
			? _call->videoIncoming()->frameSize()
			: QSize());
	}, _callLifetime);

	_call->videoOutgoing()->renderNextFrame(
	) | rpl::on_next([=] {
		const auto incoming = incomingFrameGeometry();
		const auto outgoing = outgoingFrameGeometry();
		widget()->update(outgoing);
		if (incoming.intersects(outgoing)) {
			_incoming->widget()->update();
		}
	}, _callLifetime);

	rpl::combine(
		_call->stateValue(),
		rpl::single(
			rpl::empty_value()
		) | rpl::then(_call->videoOutgoing()->renderNextFrame())
	) | rpl::on_next([=](State state, auto) {
		if (state != State::Ended
			&& state != State::EndedByOtherDevice
			&& state != State::Failed
			&& state != State::FailedHangingUp
			&& state != State::MigrationHangingUp
			&& state != State::HangingUp) {
			refreshOutgoingPreviewInBody(state);
		}
	}, _callLifetime);

	_call->errors(
	) | rpl::on_next([=](Error error) {
		const auto text = [=] {
			switch (error.type) {
			case ErrorType::NoCamera:
				return tr::lng_call_error_no_camera(tr::now);
			case ErrorType::NotVideoCall:
				return tr::lng_call_error_camera_outdated(
					tr::now,
					lt_user,
					_user->name());
			case ErrorType::NotStartedCall:
				return tr::lng_call_error_camera_not_started(tr::now);
				//case ErrorType::NoMicrophone:
				//	return tr::lng_call_error_no_camera(tr::now);
			case ErrorType::Unknown:
				return Lang::Hard::CallErrorIncompatible();
			}
			Unexpected("Error type in _call->errors().");
		}();
		uiShow()->showToast(text);
	}, _callLifetime);

	_name->setText(_user->name());
	updateStatusText(_call->state());
	updateTextColors();

	raiseButtons();

	_incoming->widget()->lower();
	_outgoingVideoBubble->setLook([=] {
		return (_call && !_call->muted()) ? Ayra::CallVoicesNow().mine : 0.;
	});
	if (_dock) {
		refreshLook();
	}
}

void Panel::createRemoteAudioMute() {
	_remoteAudioMute = base::make_unique_q<Ui::PaddingWrap<Ui::FlatLabel>>(
		widget(),
		object_ptr<Ui::FlatLabel>(
			widget(),
			tr::lng_call_microphone_off(
				lt_user,
				_user->session().changes().peerFlagsValue(
					_user,
					Data::PeerUpdate::Flag::Name
				) | rpl::map([=] { return _user->shortName(); })),
			st::callRemoteAudioMute),
		st::callTooltipPadding);
	_remoteAudioMute->setAttribute(Qt::WA_TransparentForMouseEvents);

	_remoteAudioMute->paintRequest(
	) | rpl::on_next([=] {
		auto p = QPainter(_remoteAudioMute);
		const auto r = _remoteAudioMute->rect();

		auto hq = PainterHighQualityEnabler(p);
		p.setOpacity(_controlsShownAnimation.value(
			_controlsShown ? 1. : 0.));
		p.setBrush(st::videoPlayIconBg);
		p.setPen(Qt::NoPen);
		p.drawRoundedRect(r, r.height() / 2, r.height() / 2);

		st::callTooltipMutedIcon.paint(
			p,
			st::callTooltipMutedIconPosition,
			_remoteAudioMute->width());
	}, _remoteAudioMute->lifetime());

	showControls();
	updateControlsGeometry();
}

void Panel::createRemoteLowBattery() {
	_remoteLowBattery = base::make_unique_q<Ui::PaddingWrap<Ui::FlatLabel>>(
		widget(),
		object_ptr<Ui::FlatLabel>(
			widget(),
			tr::lng_call_battery_level_low(
				lt_user,
				_user->session().changes().peerFlagsValue(
					_user,
					Data::PeerUpdate::Flag::Name
				) | rpl::map([=] { return _user->shortName(); })),
			st::callRemoteAudioMute),
		st::callTooltipPadding);
	_remoteLowBattery->setAttribute(Qt::WA_TransparentForMouseEvents);

	style::PaletteChanged(
	) | rpl::on_next([=] {
		_remoteLowBattery = nullptr;
		createRemoteLowBattery();
	}, _remoteLowBattery->lifetime());

	constexpr auto kBatterySize = QSize(29, 13);
	const auto scaledBatterySize = QSize(
		style::ConvertScale(kBatterySize.width()),
		style::ConvertScale(kBatterySize.height()));

	const auto icon = [&] {
		auto svg = QSvgRenderer(
			BatterySvg(kBatterySize, st::videoPlayIconFg->c));
		auto image = QImage(
			scaledBatterySize * style::DevicePixelRatio(),
			QImage::Format_ARGB32_Premultiplied);
		image.setDevicePixelRatio(style::DevicePixelRatio());
		image.fill(Qt::transparent);
		{
			auto p = QPainter(&image);
			svg.render(&p, Rect(scaledBatterySize));
		}
		return image;
	}();

	_remoteLowBattery->paintRequest(
	) | rpl::on_next([=] {
		auto p = QPainter(_remoteLowBattery);
		const auto r = _remoteLowBattery->rect();

		auto hq = PainterHighQualityEnabler(p);
		p.setOpacity(_controlsShownAnimation.value(
			_controlsShown ? 1. : 0.));
		p.setBrush(st::videoPlayIconBg);
		p.setPen(Qt::NoPen);
		p.drawRoundedRect(r, r.height() / 2, r.height() / 2);

		p.drawImage(
			st::callTooltipMutedIconPosition.x(),
			(r.height() - scaledBatterySize.height()) / 2,
			icon);
	}, _remoteLowBattery->lifetime());

	showControls();
	updateControlsGeometry();
}

void Panel::showRemoteLowBattery() {
	if (_remoteLowBattery) {
		_remoteLowBattery->setVisible(!_remoteAudioMute
			|| _remoteAudioMute->isHidden());
	}
}

void Panel::initLayout() {
	initGeometry();

	_name->setAttribute(Qt::WA_TransparentForMouseEvents);
	_status->setAttribute(Qt::WA_TransparentForMouseEvents);

	using UpdateFlag = Data::PeerUpdate::Flag;
	_user->session().changes().peerUpdates(
		UpdateFlag::Name
	) | rpl::filter([=](const Data::PeerUpdate &update) {
		// _user may change for the same Panel.
		return (_call != nullptr) && (update.peer == _user);
	}) | rpl::on_next([=](const Data::PeerUpdate &update) {
		_name->setText(_call->user()->name());
		updateControlsGeometry();
	}, lifetime());

	_window->raiseControls();
}

void Panel::showControls() {
	Expects(_call != nullptr);

	widget()->showChildren();
	if (_pinOnTop) {
		_pinOnTop->setVisible(!_fullScreenOrMaximized.current());
	}
	if (_rateCall) {
		hideControlsForRating();
	} else {
		_decline->setVisible(_decline->toggled());
		_cancel->setVisible(_cancel->toggled());
		_screencast->setVisible(_screencast->toggled());
		_addPeople->setVisible(_addPeople->toggled());
	}

	const auto shown = !_incomingFrameSize.isEmpty();
	_incoming->widget()->setVisible(shown);
	_name->setVisible(true);
	_status->setVisible(true);
	_userpic->setVisible(!shown);
	if (_remoteAudioMute) {
		_remoteAudioMute->setVisible(shown);
	}
	showRemoteLowBattery();
	if (_dock) {
		refreshButtonsShown();
		refreshLook();
	}
}

void Panel::closeBeforeDestroy(bool windowIsReused) {
	if (!windowIsReused) {
		window()->close();
	}
	reinitWithCall(nullptr);
	_lifetime.destroy();
}

rpl::lifetime &Panel::lifetime() {
	return _lifetime;
}

void Panel::initGeometry() {
	window()->setGeometry(panelGeometry());
	window()->setMinimumSize({ st::callWidthMin, st::callHeightMin });
	window()->show();
	updateControlsGeometry();

	_geometryLifetime = window()->geometryValue(
	) | rpl::skip(1) | rpl::on_next([=](QRect r) {
		savePanelGeometry();
	});
}

void Panel::initMediaDeviceToggles() {
	_cameraDeviceToggle = _camera->addCornerButton(
		st::callCornerButton,
		&st::callCornerButtonInactive);
	_audioDeviceToggle = _mute->entity()->addCornerButton(
		st::callCornerButton,
		&st::callCornerButtonInactive);

	_cameraDeviceToggle->setClickedCallback([=] {
		showDevicesMenu(_cameraDeviceToggle, {
			{ Webrtc::DeviceType::Camera, _call->cameraDeviceIdValue() },
		});
	});
	_cameraDeviceToggle->setAccessibleName(tr::lng_settings_call_camera(tr::now));
	_audioDeviceToggle->setClickedCallback([=] {
		showDevicesMenu(_audioDeviceToggle, {
			{ Webrtc::DeviceType::Playback, _call->playbackDeviceIdValue() },
			{ Webrtc::DeviceType::Capture, _call->captureDeviceIdValue() },
		});
	});
	_audioDeviceToggle->setAccessibleName(tr::lng_settings_call_section_output(tr::now));
}

void Panel::showDevicesMenu(
		not_null<QWidget*> button,
		std::vector<DeviceSelection> types) {
	if (!_call || _devicesMenu) {
		return;
	}
	const auto chosen = [=](Webrtc::DeviceType type, QString id) {
		switch (type) {
		case Webrtc::DeviceType::Playback:
			Core::App().settings().setCallPlaybackDeviceId(id);
			break;
		case Webrtc::DeviceType::Capture:
			Core::App().settings().setCallCaptureDeviceId(id);
			break;
		case Webrtc::DeviceType::Camera:
			Core::App().settings().setCameraDeviceId(id);
			break;
		}
		Core::App().saveSettingsDelayed();
	};
	controlsShownForce(true);
	updateControlsShown();

	_devicesMenu = MakeDeviceSelectionMenu(
		widget(),
		&Core::App().mediaDevices(),
		std::move(types),
		chosen);
	if (button == _audioDeviceToggle && !_call->conferenceInvite()) {
		_devicesMenu->addSeparator();
		Ui::AddVolumeAction(
			_devicesMenu.get(),
			_call->playbackVolume() / 200.,
			crl::guard(_call, [call = _call](float64 value) {
				call->setPlaybackVolume(base::SafeRound(value * 200));
			}),
			_devicesMenu->st().menu);
	}
	_devicesMenu->setForcedVerticalOrigin(
		Ui::PopupMenu::VerticalOrigin::Bottom);
	_devicesMenu->popup(button->mapToGlobal(QPoint())
		- QPoint(st::callDeviceSelectionMenu.menu.widthMin / 2, 0));
	QObject::connect(_devicesMenu.get(), &QObject::destroyed, window(), [=] {
		_controlsShownForceTimer.callOnce(kHideControlsQuickTimeout);
	});
}

void Panel::refreshOutgoingPreviewInBody(State state) {
	const auto inBody = (state != State::Established)
		&& (_call->videoOutgoing()->state() != Webrtc::VideoState::Inactive)
		&& !_call->videoOutgoing()->frameSize().isEmpty();
	if (_outgoingPreviewInBody == inBody) {
		return;
	}
	_outgoingPreviewInBody = inBody;
	_bodySt = inBody ? &st::callBodyWithPreview : &st::callBodyLayout;
	updateControlsGeometry();
}

void Panel::showRateCall() {
	Expects(_call != nullptr);
	Expects(_rateCall == nullptr);

	_call->takeRatingToPanel();
	const auto local = int(_call->getDurationMs() / 1000);
	_endedDuration = local ? local : _call->discardedDuration();
	_bodySt = &st::callBodyWithPreview;

	_rateCall = base::make_unique_q<RateCall>(widget());
	_rateCall->ratingValue(
	) | rpl::on_next([=](int rating) {
		if (_call) {
			_call->setRating(rating);
		}
	}, _rateCall->lifetime());
	_rateClose = base::make_unique_q<EndCloseButton>(widget());

	hideControlsForRating();
	updateControlsGeometry();
	updateTextColors();
	updateStatusText(_call->state());

	_rateCall->show();
	_rateCall->showAnimated();
	_rateClose->switchToClose(hangupCircleRect(), [=] { finishRateCall(); });

	_rateNameFade.start([=] {
		const auto value = _rateNameFade.value(1.);
		if (!_rateNameSwapped && value >= 0.5) {
			_rateNameSwapped = true;
			_name->setText(tr::lng_call_ended_title(tr::now));
			updateControlsGeometry();
		}
		_name->setOpacity(std::abs(2. * value - 1.));
	}, 0., 1., 2 * kNameFadeDuration);

	widget()->update();
}

void Panel::finishRateCall() {
	if (_call) {
		_call->finishRating();
	}
}

void Panel::hideControlsForRating() {
	if (_dock) {
		_dock->hide();
		_slide->hide();
	}
	_answerHangupRedial->hide();
	_camera->hide();
	if (_startVideo) {
		_startVideo->hide();
	}
	_decline->hide(anim::type::instant);
	_cancel->hide(anim::type::instant);
	_screencast->hide(anim::type::instant);
	_mute->hide(anim::type::instant);
	_addPeople->hide(anim::type::instant);
	if (_fingerprint) {
		_fingerprint->hide();
	}
	if (_remoteAudioMute) {
		_remoteAudioMute->hide();
	}
	if (_remoteLowBattery) {
		_remoteLowBattery->hide();
	}
	hideButtonTooltip();
}

QRect Panel::hangupCircleRect() const {
	const auto size = ButtonSize();
	const auto button = _answerHangupRedial->geometry();
	return QRect(
		button.x() + (button.width() - size) / 2,
		button.y() + (button.height() - size) / 2,
		size,
		size);
}

QRect Panel::rateCloseRect() const {
	const auto circle = hangupCircleRect();
	const auto width = std::min(
		st::callRateCloseWidth,
		widget()->width() - 2 * st::callRateCloseSkip);
	const auto height = st::callRateCloseHeight;
	return QRect(
		(widget()->width() - width) / 2,
		circle.y() + (circle.height() - height) / 2,
		width,
		height);
}

void Panel::createPinOnTop() {
	const auto wrap = _window->controlsWrap();
	_pinOnTop = base::make_unique_q<Ui::IconButton>(
		wrap ? wrap : widget().get(),
		wrap ? st::callTitlePinOnTop : st::callPinOnTop);
	const auto pinnedIcon = wrap
		? &st::callTitlePinnedIcon
		: &st::callPinnedOnTopIcon;
	const auto pinnedIconOver = wrap
		? &st::callTitlePinnedIconOver
		: &st::callPinnedOnTopIcon;
	const auto updateIcon = [=](bool pinned) {
		_pinOnTop->setIconOverride(
			pinned ? pinnedIcon : nullptr,
			pinned ? pinnedIconOver : nullptr);
	};
	const auto pin = [=](bool pin) {
		_window->setPinnedOnTop(pin);
		updateIcon(pin);
		if (_dock) {
			refreshLook();
		}
	};
	updateIcon(_window->pinnedOnTop());

	_fullScreenOrMaximized.value(
	) | rpl::on_next([=](bool fullScreenOrMaximized) {
		_pinOnTop->setVisible(!fullScreenOrMaximized);
		if (!fullScreenOrMaximized) {
			if (_unpinnedMaximized) {
				_unpinnedMaximized = false;
				pin(false);
			}
		} else if (_window->pinnedOnTop()) {
			if (_window->unpinFromTopMaximized()) {
				_unpinnedMaximized = true;
			} else {
				pin(false);
			}
		}
	}, _pinOnTop->lifetime());

	_pinOnTop->setClickedCallback([=] {
		const auto now = !_window->pinnedOnTop();
		pin(now);
		uiShow()->showToast({
			.text = { now
				? tr::lng_call_window_pinned_on_top(tr::now)
				: tr::lng_call_window_unpinned_on_top(tr::now) },
			.iconLottie = now ? u"toast/pin"_q : u"toast/unpin"_q,
			.iconLottieSize = st::toastLottieIconSize,
		});
	});
}

QRect Panel::pinOnTopRect() const {
	if (!_pinOnTop || _pinOnTop->isHidden()) {
		return QRect();
	}
	return QRect(
		_pinOnTop->mapTo(widget().get(), QPoint()),
		_pinOnTop->size());
}

void Panel::toggleFullScreen(bool fullscreen) {
	if (fullscreen) {
		window()->showFullScreen();
	} else {
		window()->showNormal();
	}
}

QRect Panel::incomingFrameGeometry() const {
	return (!_incoming || _incoming->widget()->isHidden())
		? QRect()
		: _incoming->widget()->geometry();
}

QRect Panel::outgoingFrameGeometry() const {
	return _outgoingVideoBubble->geometry();
}

void Panel::requestControlsHidden(bool hidden) {
	_hideControlsRequested = hidden;
	updateControlsShown();
}

void Panel::controlsShownForce(bool shown) {
	_controlsShownForce = shown;
	if (shown) {
		_controlsShownForceTimer.cancel();
	}
	updateControlsShown();
}

void Panel::updateControlsShown() {
	const auto shown = !_incoming
		|| _incoming->widget()->isHidden()
		|| _controlsShownForce
		|| _rateCall
		|| !_hideControlsRequested;
	if (_controlsShown != shown) {
		_controlsShown = shown;
		if (!shown) {
			hideButtonTooltip();
		}
		_controlsShownAnimation.start([=] {
			updateControlsGeometry();
		}, shown ? 0. : 1., shown ? 1. : 0., st::slideDuration);
		updateControlsGeometry();
	}
}

void Panel::updateControlsGeometry() {
	if (widget()->size().isEmpty()) {
		return;
	}
	if (_incoming) {
		refreshIncomingGeometry();
	}
	const auto shown = _controlsShownAnimation.value(
		_controlsShown ? 1. : 0.);
	if (_fingerprint) {
#ifndef Q_OS_MACOS
		const auto minLeft = (_window->controlsGeometry().center().x()
			< widget()->width() / 2);
		_incoming->setControlsAlignment(minLeft
			? style::al_left
			: style::al_right);
#else // !Q_OS_MACOS
		const auto minLeft = true;
#endif // _controls
		const auto desired = st::callFingerprintTop;
		const auto top = anim::interpolate(
			-_fingerprint->height(),
			st::callFingerprintTop,
			shown);
		if (minLeft) {
			_fingerprint->moveToRight(desired, top);
		} else {
			_fingerprint->moveToLeft(desired, top);
		}
	}
	if (_pinOnTop) {
		if (_window->controlsWrap()) {
			const auto controls = _window->controlsGeometry();
			const auto onTheLeft = (controls.center().x()
				< widget()->width() / 2);
			_pinOnTop->move(
				(onTheLeft
					? (controls.x() + controls.width())
					: (controls.x() - _pinOnTop->width())),
				controls.y());
		} else {
			_pinOnTop->moveToRight(0, 0);
		}
	}
	const auto innerHeight = std::max(widget()->height(), st::callHeightMin);
	const auto innerWidth = widget()->width() - 2 * st::callInnerPadding;
	const auto availableTop = st::callFingerprintTop
		+ (_fingerprint ? _fingerprint->height() : 0)
		+ st::callFingerprintBottom;
	const auto available = widget()->height()
		- st::callBottomControlsHeight
		- availableTop;
	const auto bodyContentHeight = _bodySt->height
		+ (_conferenceParticipants
			? (_bodySt->participantsTop - _bodySt->statusTop)
			: 0);
	const auto bodyPreviewSizeMax = st::callOutgoingPreviewMin
		+ ((st::callOutgoingPreview
			- st::callOutgoingPreviewMin)
			* (innerHeight - st::callHeightMin)
			/ (st::callHeight - st::callHeightMin));
	const auto bodyPreviewHeightMax = std::max(
		available - bodyContentHeight - 3 * st::callOutgoingPreviewSkipMin,
		st::callOutgoingPreviewMin.height());
	const auto bodyPreviewSize = QSize(
		std::min(
			bodyPreviewSizeMax.width(),
			std::min(innerWidth, st::callOutgoingPreviewMax.width())),
		std::min({
			bodyPreviewSizeMax.height(),
			st::callOutgoingPreviewMax.height(),
			bodyPreviewHeightMax,
		}));
	const auto rateHeight = _rateCall
		? (st::callRateSkip + st::callRateHeight)
		: 0;
	const auto contentHeight = bodyContentHeight
		+ rateHeight
		+ (_outgoingPreviewInBody ? bodyPreviewSize.height() : 0);
	const auto remainingHeight = std::max(available - contentHeight, 0);
	const auto skipHeight = remainingHeight
		/ (_outgoingPreviewInBody ? 3 : 2);

	_bodyTop = availableTop + skipHeight;
	_buttonsTopShown = availableTop + available;
	_buttonsTop = anim::interpolate(
		widget()->height(),
		_buttonsTopShown,
		shown);
	const auto previewTop = _bodyTop + bodyContentHeight + skipHeight;

	_userpic->setGeometry(
		(widget()->width() - _bodySt->photoSize) / 2,
		_bodyTop + _bodySt->photoTop,
		_bodySt->photoSize);
	_userpic->setMuteLayout(
		_bodySt->mutePosition,
		_bodySt->muteSize,
		_bodySt->muteStroke);

	const auto cat = _bodySt->photoSize * 5 / 2;
	_catRect = QRect(
		(widget()->width() - cat) / 2,
		(_bodyTop
			+ _bodySt->photoTop
			+ _bodySt->photoSize / 2
			- cat / 2),
		cat,
		cat);
	if (videoShown()) {
		const auto bubble = outgoingFrameGeometry();
		const auto taken = bubble.isEmpty() ? 0 : bubble.width();
		const auto left = S(28);
		_name->resizeToNaturalWidth(std::max(
			widget()->width() - 2 * left - taken,
			S(100)));
		_name->moveToLeft(
			left,
			(_buttonsTopShown
				- S(20)
				- _status->height()
				- _name->height()));
	} else {
		_name->resizeToNaturalWidth(innerWidth);
		_name->moveToLeft(
			(widget()->width() - _name->width()) / 2,
			_bodyTop + _bodySt->nameTop);
	}
	if (!_rateNameFade.animating()) {
		_name->setOpacity(videoShown() ? shown : 1.);
	}
	_status->setOpacity(videoShown() ? shown : 1.);
	updateStatusGeometry();

	if (_rateCall) {
		_rateCall->setGeometry(
			(widget()->width() - st::callRateWidth) / 2,
			_bodyTop + bodyContentHeight + st::callRateSkip,
			st::callRateWidth,
			RateCall::Height());
	}

	if (_remoteAudioMute) {
		_remoteAudioMute->moveToLeft(
			(widget()->width() - _remoteAudioMute->width()) / 2,
			anim::interpolate(
				-_remoteAudioMute->height(),
				S(60),
				shown));
		_remoteAudioMute->update();
		_remoteAudioMute->entity()->setOpacity(shown);
	}
	if (_remoteLowBattery) {
		_remoteLowBattery->moveToLeft(
			(widget()->width() - _remoteLowBattery->width()) / 2,
			anim::interpolate(
				-_remoteLowBattery->height(),
				S(60),
				shown));
		_remoteLowBattery->update();
		_remoteLowBattery->entity()->setOpacity(shown);
	}

	if (_outgoingPreviewInBody) {
		_outgoingVideoBubble->updateGeometry(
			VideoBubble::DragMode::None,
			QRect(
				(widget()->width() - bodyPreviewSize.width()) / 2,
				previewTop,
				bodyPreviewSize.width(),
				bodyPreviewSize.height()));
	} else if (_outgoingVideoBubble) {
		updateOutgoingVideoBubbleGeometry();
	}

	updateHangupGeometry();
	if (_rateClose) {
		_rateClose->setGeometry(rateCloseRect());
	}
	updateButtonTooltipGeometry();
}

void Panel::updateOutgoingVideoBubbleGeometry() {
	Expects(!_outgoingPreviewInBody);

	const auto size = st::callOutgoingDefaultSize;
	_outgoingVideoBubble->updateGeometry(
		VideoBubble::DragMode::SnapToCorners,
		widget()->rect().marginsRemoved({
			S(26),
			S(26),
			S(26),
			S(26) + anim::interpolate(
				0,
				DockHeight() + S(24),
				_controlsShownAnimation.value(_controlsShown ? 1. : 0.)),
		}),
		size);
}

bool Panel::videoShown() const {
	return _incoming && !_incomingFrameSize.isEmpty();
}

Ayra::CallLook Panel::look() const {
	return Ayra::CallLookFor(videoShown());
}

QString Panel::endText() const {
	switch (_answerHangupRedialState.value_or(
		AnswerHangupRedialState::Hangup)) {
	case AnswerHangupRedialState::Answer: return tr::lng_call_accept(tr::now);
	case AnswerHangupRedialState::Hangup:
		return tr::lng_call_end_call(tr::now);
	case AnswerHangupRedialState::Redial: return tr::lng_call_redial(tr::now);
	case AnswerHangupRedialState::StartCall:
		return tr::lng_call_start(tr::now);
	}
	Unexpected("State in Panel::endText.");
}

void Panel::setupLook() {
	using State = Ui::CallButton::PaintState;
	const auto single = QSize(ButtonSize(), ButtonSize());

	_dock = base::make_unique_q<Ui::RpWidget>(widget());
	_dock->setAttribute(Qt::WA_TransparentForMouseEvents);
	_dock->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(_dock.get());
		Ayra::PaintCallGlass(
			p,
			QRectF(_dock->rect()),
			style::ConvertScaleExact(26.),
			look());
	}, _dock->lifetime());
	_slide = base::make_unique_q<Ayra::CallSlide>(
		widget(),
		crl::guard(this, [=] {
			if (_call && _call->isIncomingWaiting()) {
				_call->answer();
			}
		}),
		crl::guard(this, [=] {
			if (_call) {
				_call->hangup();
			}
		}));

	const auto setup = [&](
			not_null<Ui::CallButton*> button,
			Fn<Ayra::CallButtonLook(float64 progress)> what) {
		button->setLabelShown(false);
		button->setCustomPaint([=](QPainter &p, State state) {
			Ayra::PaintCallButton(
				p,
				button->size(),
				what(state.progress),
				look(),
				state.over,
				state.down);
		}, single);
	};
	const auto standalone = [=] {
		return _buttonsKind == ButtonsKind::Incoming;
	};
	setup(_answerHangupRedial.get(), [=](float64) {
		const auto red = (_answerHangupRedialState
			== AnswerHangupRedialState::Hangup);
		return Ayra::CallButtonLook{
			.icon = red ? Ayra::CallIcon::HangUp : Ayra::CallIcon::Phone,
			.text = _endCompact ? QString() : endText(),
			.accent = !red,
			.red = red,
		};
	});
	setup(_cancel->entity(), [=](float64) {
		return Ayra::CallButtonLook{ .icon = Ayra::CallIcon::Close };
	});
	setup(_decline->entity(), [=](float64) {
		return Ayra::CallButtonLook{
			.icon = Ayra::CallIcon::HangUp,
			.red = true,
		};
	});
	setup(_screencast->entity(), [=](float64 progress) {
		return Ayra::CallButtonLook{
			.icon = Ayra::CallIcon::Screen,
			.accent = (progress < 0.5),
		};
	});
	setup(_camera.get(), [=](float64 progress) {
		return Ayra::CallButtonLook{
			.icon = Ayra::CallIcon::Camera,
			.accent = (progress < 0.5),
			.glass = standalone(),
		};
	});
	setup(_mute->entity(), [=](float64 progress) {
		const auto muted = (progress > 0.5);
		return Ayra::CallButtonLook{
			.icon = (muted
				? Ayra::CallIcon::MicrophoneOff
				: Ayra::CallIcon::Microphone),
			.accent = muted,
			.glass = standalone(),
			.level = _liveMine,
		};
	});
	setup(_addPeople->entity(), [=](float64) {
		return Ayra::CallButtonLook{ .icon = Ayra::CallIcon::AddPeople };
	});

	const auto corner = [&](not_null<Ui::CallButton*> button) {
		const auto size = S(20);
		button->setCustomPaint([=](QPainter &p, State state) {
			Ayra::PaintCallCorner(p, button->size(), look(), state.over);
		}, QSize(size, size));
		button->move(ButtonSize() - size, 0);
	};
	corner(_cameraDeviceToggle);
	corner(_audioDeviceToggle);

	_liveStarted = crl::now();
	_live.init([=](crl::time now) {
		return liveTick(now);
	});
	PowerSaving::OnValue(
		PowerSaving::kCalls
	) | rpl::on_next([=](bool off) {
		if (off || anim::Disabled()) {
			_live.stop();
			_liveMine = 0.;
		} else {
			_live.start();
		}
	}, lifetime());

	raiseButtons();
	_window->raiseControls();
	refreshButtonsShown();
	refreshLook();
}

bool Panel::liveTick(crl::time now) {
	if (!_call || !_background) {
		return true;
	} else if (!isVisible()
		|| window()->isMinimized()
		|| (now - _livePainted < kLiveEach)) {
		return true;
	}
	_livePainted = now;
	const auto voices = Ayra::CallVoicesNow();
	const auto mine = _call->muted() ? 0. : voices.mine;
	if (std::abs(_liveMine - mine) > 0.01 || (!mine && _liveMine)) {
		_liveMine = mine;
		_mute->entity()->update();
	}
	if (videoShown()) {
		return true;
	}
	if (_buttonsKind == ButtonsKind::Incoming) {
		_slide->tick((now - _liveStarted) / 1000.);
	}
	if (now - _liveBackdrop >= kBackdropEach && isActive()) {
		_liveBackdrop = now;
		_background->advance(now);
		widget()->update();
	} else {
		widget()->update(_catRect);
	}
	return true;
}

void Panel::refreshLook() {
	const auto video = videoShown();
	_window->setControlsStyle(video ? st::callTitle : st::callTitleAyra);
	if (_pinOnTop && _window->controlsWrap()) {
		const auto pinned = _window->pinnedOnTop();
		_pinOnTop->setIconOverride(
			(pinned
				? (video ? &st::callTitlePinnedIcon : &st::callAyraPinnedIcon)
				: (video ? nullptr : &st::callAyraPinIcon)),
			(pinned
				? (video
					? &st::callTitlePinnedIconOver
					: &st::callAyraPinnedIconOver)
				: (video ? nullptr : &st::callAyraPinIconOver)));
	}
	updateTextColors();
	updateControlsGeometry();
	for (const auto &button : bottomButtons()) {
		button->update();
	}
	if (_dock) {
		_dock->update();
		_slide->update();
	}
	if (_fingerprint) {
		_fingerprint->update();
	}
}

void Panel::setButtonsKind(ButtonsKind kind) {
	if (_buttonsKind == kind) {
		refreshButtonsShown();
		return;
	}
	const auto was = std::exchange(_buttonsKind, kind);
	if (was == ButtonsKind::Incoming && !window()->isHidden()) {
		_dockShown.start(
			[=] { updateHangupGeometry(); },
			0.,
			1.,
			2 * st::slideDuration,
			anim::easeOutCirc);
	}
	refreshButtonsShown();
}

void Panel::raiseButtons() {
	if (_dock) {
		_dock->raise();
	}
	_answerHangupRedial->raise();
	_decline->raise();
	_cancel->raise();
	_screencast->raise();
	_camera->raise();
	if (_startVideo) {
		_startVideo->raise();
	}
	_mute->raise();
	_addPeople->raise();
	if (_slide) {
		_slide->raise();
	}
}

void Panel::refreshButtonsShown() {
	if (!_dock) {
		return;
	} else if (_rateCall) {
		hideControlsForRating();
		return;
	}
	const auto kind = _buttonsKind;
	const auto incoming = (kind == ButtonsKind::Incoming);
	const auto talk = (kind == ButtonsKind::Talk);
	const auto toggle = [&](auto &&button, bool shown, anim::type type) {
		button->toggle(shown, type);
		if (type == anim::type::instant || !button->animating()) {
			button->setVisible(shown);
		}
	};
	const auto instant = anim::type::instant;
	_slide->setVisible(incoming);
	_dock->setVisible(!incoming);
	_answerHangupRedial->setVisible(!incoming);
	toggle(_decline, false, instant);
	toggle(
		_cancel,
		kind == ButtonsKind::Busy || kind == ButtonsKind::Confirm,
		instant);
	toggle(_mute, incoming || talk, instant);
	toggle(_screencast, talk, instant);
	toggle(
		_addPeople,
		talk && _conferenceSupported,
		(talk && !window()->isHidden()) ? anim::type::normal : instant);
	_camera->setVisible(!_startVideo && (incoming || talk));
	if (_startVideo) {
		_startVideo->setVisible(kind == ButtonsKind::Confirm);
	}
	updateHangupGeometry();
}

void Panel::updateHangupGeometry() {
	if (!_dock) {
		return;
	}
	const auto width = widget()->width();
	const auto size = ButtonSize();
	const auto height = DockHeight();
	if (_buttonsKind == ButtonsKind::Incoming) {
		const auto compact = (width < S(640));
		const auto gap = compact ? S(8) : S(14);
		const auto slideHeight = S(84);
		const auto slideWidth = compact
			? (width - 2 * st::callInnerPadding - 2 * (size + gap))
			: S(440);
		const auto left = (width - slideWidth) / 2;
		const auto top = _buttonsTop + height - slideHeight;
		const auto sideTop = top + (slideHeight - size) / 2;
		_slide->setCompact(compact);
		_slide->setGeometry(left, top, slideWidth, slideHeight);
		_camera->moveToLeft(left - gap - size, sideTop);
		_mute->moveToLeft(left + slideWidth + gap, sideTop);
		return;
	}
	const auto pad = S(10);
	const auto skip = S(6);
	auto buttons = std::vector<not_null<QWidget*>>();
	switch (_buttonsKind) {
	case ButtonsKind::Confirm:
		if (_startVideo) {
			buttons.push_back(_startVideo.get());
		}
		buttons.push_back(_cancel.get());
		break;
	case ButtonsKind::Busy:
		buttons.push_back(_cancel.get());
		break;
	default:
		buttons.push_back(_screencast.get());
		buttons.push_back(_camera.get());
		buttons.push_back(_mute.get());
		if (_conferenceSupported) {
			buttons.push_back(_addPeople.get());
		}
		break;
	}
	const auto before = 2 * pad
		+ int(buttons.size()) * (size + skip)
		+ S(8);
	const auto full = Ayra::CallButtonWidth(endText());
	_endCompact = (before + full > width - 2 * st::callInnerPadding);
	const auto endWidth = _endCompact ? size : full;
	_answerHangupRedial->setCustomSize({ endWidth, size });

	const auto shown = _dockShown.value(1.);
	const auto top = _buttonsTop
		+ int(base::SafeRound((1. - shown) * (height + S(40))));
	const auto dockWidth = before + endWidth;
	const auto left = (width - dockWidth) / 2;
	_dock->setGeometry(left, top, dockWidth, height);

	const auto buttonTop = top + (height - size) / 2;
	auto x = left + pad;
	for (const auto &button : buttons) {
		button->move(x, buttonTop);
		x += size + skip;
	}
	_answerHangupRedial->move(
		left + dockWidth - pad - endWidth,
		buttonTop);
}

void Panel::updateStatusGeometry() {
	if (widget()->size().isEmpty()) {
		return;
	}
	const auto &icon = st::callRateEndedIcon;
	const auto showIcon = (_rateCall && _endedDuration > 0);
	const auto skip = showIcon
		? (icon.width() + st::callRateEndedSkip)
		: 0;
	_status->resizeToNaturalWidth(
		widget()->width() - 2 * st::callInnerPadding - skip);
	if (videoShown()) {
		_status->moveToLeft(_name->x(), _name->y() + _name->height());
		_rateEndedIconPosition = QPoint();
		return;
	}
	const auto top = _bodyTop + _bodySt->statusTop;
	const auto left = (widget()->width() - _status->width() - skip) / 2;
	_status->moveToLeft(left + skip, top);
	_rateEndedIconPosition = showIcon
		? QPoint(left, top + (_status->height() - icon.height()) / 2)
		: QPoint();
}

auto Panel::bottomButtons() const
-> std::vector<not_null<Ui::CallButton*>> {
	auto result = std::vector<not_null<Ui::CallButton*>>{
		_answerHangupRedial.get(),
		_decline->entity(),
		_cancel->entity(),
		_screencast->entity(),
		_camera.get(),
		_mute->entity(),
		_addPeople->entity(),
	};
	if (_startVideo) {
		result.push_back(_startVideo.get());
	}
	return result;
}

void Panel::setupButtonTooltip(not_null<Ui::CallButton*> button) {
	const auto over = button->lifetime().make_state<bool>(false);
	button->events(
	) | rpl::on_next([=](not_null<QEvent*> e) {
		const auto type = e->type();
		if (type == QEvent::Enter) {
			// Enter events may come from widget destructors,
			// in that case sync-showing tooltip crashes the whole thing.
			*over = true;
			crl::on_main(button, [=] {
				if (*over) {
					showButtonTooltip(button);
				}
			});
		} else if (type == QEvent::Leave) {
			*over = false;
			crl::on_main(button, [=] {
				if (!*over && _buttonTooltipFor == button) {
					hideButtonTooltip();
				}
			});
		}
	}, button->lifetime());
}

void Panel::showButtonTooltip(not_null<Ui::CallButton*> button) {
	hideButtonTooltip();
	if (!_controlsShown
		|| button->isHidden()
		|| (button == _answerHangupRedial.get() && !_endCompact)) {
		return;
	}
	const auto label = Ui::CreateChild<Ui::FlatLabel>(
		widget().get(),
		button->textValue(),
		st::groupCallNiceTooltipLabel);
	label->naturalWidthValue() | rpl::on_next([=](int width) {
		label->resizeToWidth(width);
		updateButtonTooltipGeometry();
	}, label->lifetime());
	_buttonTooltip.create(
		widget().get(),
		object_ptr<Ui::RpWidget>::fromRaw(label),
		st::groupCallNiceTooltip);
	const auto raw = _buttonTooltip.data();
	const auto weak = base::make_weak(raw);
	raw->setAttribute(Qt::WA_TransparentForMouseEvents);
	raw->setHiddenCallback([=] {
		delete weak.get();
	});
	raw->raise();
	_buttonTooltipFor = button;
	updateButtonTooltipGeometry();
	raw->toggleAnimated(true);
}

void Panel::hideButtonTooltip() {
	_buttonTooltipFor = nullptr;
	if (_buttonTooltip) {
		_buttonTooltip.release()->toggleAnimated(false);
	}
}

void Panel::updateButtonTooltipGeometry() {
	if (!_buttonTooltip) {
		return;
	} else if (!_buttonTooltipFor || _buttonTooltipFor->isHidden()) {
		hideButtonTooltip();
		return;
	}
	const auto button = _buttonTooltipFor.data();
	const auto geometry = QRect(
		button->mapTo(widget().get(), QPoint()),
		button->size());
	const auto countPosition = [=](QSize size) {
		const auto skip = st::callInnerPadding;
		const auto left = std::clamp(
			geometry.center().x() - size.width() / 2,
			skip,
			std::max(widget()->width() - skip - size.width(), skip));
		return QPoint(
			left,
			geometry.y() - st::groupCallNiceTooltipTop - size.height());
	};
	_buttonTooltip->pointAt(geometry, RectPart::Top, countPosition);
}

void Panel::paint(QRect clip) {
	auto p = QPainter(widget());

	auto region = QRegion(clip);
	if (!_incoming->widget()->isHidden()) {
		region = region.subtracted(QRegion(_incoming->widget()->geometry()));
	}

	if (_background) {
		_background->paint(p, widget()->size(), region);
	} else {
		for (const auto &rect : region) {
			p.fillRect(rect, st::callBgOpaque);
		}
	}

	if (!videoShown()
		&& Ayra::Features::Get().cat.current()
		&& clip.intersects(_catRect)) {
		const auto calling = (_buttonsKind == ButtonsKind::Incoming);
		Ayra::PaintCallCat(
			p,
			QRectF(_catRect).center(),
			_bodySt->photoSize / 2.,
			(crl::now() - _liveStarted) / 1000.,
			(_rateCall || calling) ? 0. : Ayra::CallVoicesNow().remote,
			calling && !_rateCall,
			look());
	}

	if (_rateCall && !_rateEndedIconPosition.isNull()) {
		st::callRateEndedIcon.paint(
			p,
			_rateEndedIconPosition,
			widget()->width(),
			look().text);
	}

	if (_incoming && _incoming->widget()->isHidden()) {
		_call->videoIncoming()->markFrameShown();
	}
}

bool Panel::handleClose() const {
	if (_call) {
		if (_call->ratingInPanel()) {
			_call->finishRating();
		} else if (_call->state() == Call::State::WaitingUserConfirmation
			|| _call->state() == Call::State::Busy
			|| _call->state() == Call::State::Starting
			|| _call->state() == Call::State::WaitingIncoming) {
			_call->hangup();
		} else {
			window()->hide();
			if (Platform::IsWayland()) {
				if (const auto handle = window()->windowHandle()) {
					handle->destroy();
				}
			}
		}
		return true;
	}
	return false;
}

not_null<Ui::RpWindow*> Panel::window() const {
	return _window->window();
}

not_null<Ui::RpWidget*> Panel::widget() const {
	return _window->widget();
}

not_null<UserData*> Panel::user() const {
	return _user;
}

void Panel::stateChanged(State state) {
	Expects(_call != nullptr);

	updateStatusText(state);

	const auto isBusy = (state == State::Busy);
	const auto isWaitingUser = (state == State::WaitingUserConfirmation);
	_window->togglePowerSaveBlocker(!isBusy && !isWaitingUser);

	if (!_rateCall
		&& _call->ratingRequested()
		&& !window()->isHidden()
		&& (state == State::Ended || state == State::EndedByOtherDevice)) {
		showRateCall();
	}

	if ((state != State::HangingUp)
		&& (state != State::MigrationHangingUp)
		&& (state != State::Ended)
		&& (state != State::EndedByOtherDevice)
		&& (state != State::FailedHangingUp)
		&& (state != State::Failed)) {
		if (_startVideo && !isWaitingUser) {
			_startVideo = nullptr;
		} else if (!_startVideo && isWaitingUser) {
			_startVideo = base::make_unique_q<Ui::CallButton>(
				widget(),
				st::callStartVideo);
			_startVideo->setLabelShown(false);
			_startVideo->setCustomPaint([=](
					QPainter &p,
					Ui::CallButton::PaintState state) {
				Ayra::PaintCallButton(p, _startVideo->size(), {
					.icon = Ayra::CallIcon::Camera,
				}, look(), state.over, state.down);
			}, QSize(ButtonSize(), ButtonSize()));
			_startVideo->show();
			_startVideo->raise();
			setupButtonTooltip(_startVideo.get());
			_startVideo->setText(tr::lng_call_start_video());
			_startVideo->setAccessibleName(tr::lng_call_start_video(tr::now));
			_startVideo->clicks() | rpl::map_to(true) | rpl::start_to_stream(
				_startOutgoingRequests,
				_startVideo->lifetime());
		}
		const auto incomingWaiting = _call->isIncomingWaiting();
		setButtonsKind(incomingWaiting
			? ButtonsKind::Incoming
			: isBusy
			? ButtonsKind::Busy
			: isWaitingUser
			? ButtonsKind::Confirm
			: ButtonsKind::Talk);
		const auto answerHangupRedialState = incomingWaiting
			? AnswerHangupRedialState::Answer
			: isBusy
			? AnswerHangupRedialState::Redial
			: isWaitingUser
			? AnswerHangupRedialState::StartCall
			: AnswerHangupRedialState::Hangup;
		if (_answerHangupRedialState != answerHangupRedialState) {
			_answerHangupRedialState = answerHangupRedialState;
			refreshAnswerHangupRedialLabel();
		}
		if (!_call->isKeyShaForFingerprintReady()) {
			_fingerprint = nullptr;
		} else if (!_fingerprint) {
			_fingerprint = CreateFingerprintAndSignalBars(
				widget(),
				_call,
				[=] { return look(); });
			updateControlsGeometry();
		}
	}
}

void Panel::refreshAnswerHangupRedialLabel() {
	Expects(_answerHangupRedialState.has_value());

	const auto phrase = [&] {
		switch (*_answerHangupRedialState) {
		case AnswerHangupRedialState::Answer: return tr::lng_call_accept;
		case AnswerHangupRedialState::Hangup: return tr::lng_call_end_call;
		case AnswerHangupRedialState::Redial: return tr::lng_call_redial;
		case AnswerHangupRedialState::StartCall: return tr::lng_call_start;
		}
		Unexpected("AnswerHangupRedialState value.");
	}();
	_answerHangupRedial->setText(phrase());
	_answerHangupRedial->setAccessibleName(phrase(tr::now));
	updateHangupGeometry();
	_answerHangupRedial->update();
}

void Panel::updateStatusText(State state) {
	auto statusText = [this, state]() -> QString {
		if (_rateCall && _endedDuration > 0) {
			return Ui::FormatDurationText(_endedDuration);
		}
		switch (state) {
		case State::Starting:
		case State::WaitingInit:
		case State::WaitingInitAck:
		case State::MigrationHangingUp: return tr::lng_call_status_connecting(tr::now);
		case State::Established: {
			if (_call) {
				auto durationMs = _call->getDurationMs();
				auto durationSeconds = durationMs / 1000;
				startDurationUpdateTimer(durationMs);
				return Ui::FormatDurationText(durationSeconds);
			}
			return tr::lng_call_status_ended(tr::now);
		} break;
		case State::FailedHangingUp:
		case State::Failed: return tr::lng_call_status_failed(tr::now);
		case State::HangingUp: return tr::lng_call_status_hanging(tr::now);
		case State::Ended:
		case State::EndedByOtherDevice: return tr::lng_call_status_ended(tr::now);
		case State::ExchangingKeys: return tr::lng_call_status_exchanging(tr::now);
		case State::Waiting: return tr::lng_call_status_waiting(tr::now);
		case State::Requesting: return tr::lng_call_status_requesting(tr::now);
		case State::WaitingIncoming:
			return (_call->conferenceInvite()
				? tr::lng_call_status_group_invite(tr::now)
				: tr::lng_call_status_incoming(tr::now));
		case State::Ringing: return tr::lng_call_status_ringing(tr::now);
		case State::Busy: return tr::lng_call_status_busy(tr::now);
		case State::WaitingUserConfirmation: return tr::lng_call_status_sure(tr::now);
		}
		Unexpected("State in stateChanged()");
	};
	_status->setText(statusText());
	updateStatusGeometry();
}

void Panel::updateTextColors() {
	const auto now = look();
	_name->setTextColorOverride(now.text);
	_status->setTextColorOverride(_rateCall ? now.text : now.sub);
	if (_rateCall) {
		_rateCall->setTextColorOverride(now.text);
		_rateCall->setCardOverlay(now.glass);
	}
}

void Panel::startDurationUpdateTimer(crl::time currentDuration) {
	auto msTillNextSecond = 1000 - (currentDuration % 1000);
	_updateDurationTimer.callOnce(msTillNextSecond + 5);
}

} // namespace Calls
