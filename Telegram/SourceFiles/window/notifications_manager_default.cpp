/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "window/notifications_manager_default.h"

#include "base/platform/base_platform_last_input.h"
#include "base/call_delayed.h"
#include "base/unixtime.h"
#include "base/qt_signal_producer.h"
#include "chat_helpers/emoji_suggestions_widget.h"
#include "chat_helpers/message_field.h"
#include "core/application.h"
#include "core/ui_integration.h"
#include "data/stickers/data_custom_emoji.h"
#include "data/data_document.h"
#include "data/data_document_media.h"
#include "data/data_file_origin.h"
#include "data/data_forum_topic.h"
#include "data/data_media_types.h"
#include "data/data_photo.h"
#include "data/data_photo_media.h"
#include "data/data_premium_limits.h"
#include "data/data_saved_sublist.h"
#include "data/data_session.h"
#include "dialogs/ui/dialogs_layout.h"
#include "history/view/history_view_item_preview.h"
#include "history/history.h"
#include "history/history_item.h"
#include "lang/lang_keys.h"
#include "main/main_account.h"
#include "main/main_session.h"
#include "platform/platform_notifications_manager.h"
#include "platform/platform_specific.h"
#include "storage/file_download.h"
#include "ui/platform/ui_platform_utility.h"
#include "ui/text/text_options.h"
#include "ui/text/text_utilities.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/buttons.h"
#include "ui/emoji_config.h"
#include "ui/image/image.h"
#include "ui/image/image_prepare.h"
#include "ui/empty_userpic.h"
#include "ui/painter.h"
#include "ui/power_saving.h"
#include "ui/ui_utility.h"
#include "window/window_controller.h"

#include "styles/style_dialogs.h"
#include "styles/style_layers.h"
#include "styles/style_window.h"

#include <QtGui/QGuiApplication>
#include <QtGui/QScreen>

// AyraGram includes
#include "ayra/ayra_settings.h"
#include "ayra/ui/ayra_notify.h"
#include "ayra/features/streamer_mode/streamer_mode.h"
#include "ayra/utils/telegram_helpers.h"

namespace Window {
namespace Notifications {
namespace Default {
namespace {

[[nodiscard]] int NotifyWidth() {
	const auto corner = Core::App().settings().notificationsCorner();
	return Core::Settings::IsTopCenterCorner(corner)
		? int(st::notifyWidth * 1.5)
		: st::notifyWidth;
}

[[nodiscard]] QPoint notificationStartPosition() {
	const auto corner = Core::App().settings().notificationsCorner();
	const auto r = NotificationDisplayRect(Core::App().activePrimaryWindow());
	const auto isLeft = Core::Settings::IsLeftCorner(corner);
	const auto isTop = Core::Settings::IsTopCorner(corner);
	auto x = (isLeft == rtl())
		? (r.x() + r.width() - NotifyWidth() - st::notifyDeltaX)
		: (r.x() + st::notifyDeltaX);
	const auto y = isTop ? r.y() : (r.y() + r.height());

	if (Core::Settings::IsTopCenterCorner(corner)) {
		x = (r.x() + r.width() / 2 - NotifyWidth() / 2);
	}

	return QPoint(x, y);
}

internal::Widget::Direction notificationShiftDirection() {
	auto isTop = Core::Settings::IsTopCorner(Core::App().settings().notificationsCorner());
	return isTop ? internal::Widget::Direction::Down : internal::Widget::Direction::Up;
}

// Where a card comes from and where it leaves to.
[[nodiscard]] QPoint SlideShift() {
	const auto corner = Core::App().settings().notificationsCorner();
	return Core::Settings::IsTopCenterCorner(corner)
		? QPoint(0, -st::notifySlide)
		: (Core::Settings::IsLeftCorner(corner) == rtl())
		? QPoint(st::notifySlide, 0)
		: QPoint(-st::notifySlide, 0);
}

void PaintCross(QPainter &p, QRectF rect, QColor color) {
	const auto size = style::ConvertScaleExact(9.);
	const auto center = rect.center();
	const auto half = QPointF(size, size) / 2.;
	const auto other = QPointF(size, -size) / 2.;
	p.setPen(QPen(
		color,
		style::ConvertScaleExact(1.5),
		Qt::SolidLine,
		Qt::RoundCap));
	p.drawLine(center - half, center + half);
	p.drawLine(center - other, center + other);
}

void PaintArrow(QPainter &p, QRectF rect, QColor color) {
	const auto one = style::ConvertScaleExact(1.);
	const auto center = rect.center();
	p.setPen(QPen(
		color,
		1.8 * one,
		Qt::SolidLine,
		Qt::RoundCap,
		Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);
	const auto top = center - QPointF(0, 5.5 * one);
	p.drawLine(center + QPointF(0, 5.5 * one), top);
	p.drawPolyline(QPolygonF({
		top + QPointF(-4.5 * one, 4.5 * one),
		top,
		top + QPointF(4.5 * one, 4.5 * one),
	}));
}

} // namespace

std::unique_ptr<Manager> Create(System *system) {
	return std::make_unique<Manager>(system);
}

Manager::Manager(System *system)
: Notifications::Manager(system)
, _inputCheckTimer([=] { checkLastInput(); }) {
	system->settingsChanged(
	) | rpl::on_next([=](ChangeType change) {
		settingsChanged(change);
	}, _lifetime);

	// Notifications are kept in the queue while there are no screens.
	base::qt_signal_producer(
		qApp,
		&QGuiApplication::screenAdded
	) | rpl::filter([=] {
		return !_queuedNotifications.empty();
	}) | rpl::on_next([=] {
		showNextFromQueue();
	}, _lifetime);
}

Manager::QueuedNotification::QueuedNotification(NotificationFields &&fields)
: history(fields.item->history())
, topicRootId(fields.item->topicRootId())
, monoforumPeerId(ItemContextId(fields.item).monoforumPeerId)
, peer(history->peer)
, reaction(fields.reactionId)
, author(!fields.reactionFrom
	? fields.item->notificationHeader()
	: (fields.reactionFrom != peer)
	? fields.reactionFrom->name()
	: QString())
, item((fields.forwardedCount < 2) ? fields.item.get() : nullptr)
, forwardedCount(fields.forwardedCount)
, fromScheduled(reaction.empty() && (fields.item->out() || peer->isSelf())
	&& fields.item->isFromScheduled()) {
}

QPixmap Manager::hiddenUserpicPlaceholder() const {
	if (_hiddenUserpicPlaceholder.isNull()) {
		const auto ratio = style::DevicePixelRatio();
		_hiddenUserpicPlaceholder = Ui::PixmapFromImage(
			LogoNoMargin().scaled(
				st::notifyPhotoSize * ratio,
				st::notifyPhotoSize * ratio,
				Qt::IgnoreAspectRatio,
				Qt::SmoothTransformation));
		_hiddenUserpicPlaceholder.setDevicePixelRatio(ratio);
	}
	return _hiddenUserpicPlaceholder;
}

bool Manager::hasReplyingNotification() const {
	for (const auto &notification : _notifications) {
		if (notification->isReplying()) {
			return true;
		}
	}
	return false;
}

void Manager::settingsChanged(ChangeType change) {
	if (change == ChangeType::Corner) {
		auto startPosition = notificationStartPosition();
		auto shiftDirection = notificationShiftDirection();
		for (const auto &notification : _notifications) {
			notification->updatePosition(startPosition, shiftDirection);
		}
		if (_hideAll) {
			_hideAll->updatePosition(startPosition, shiftDirection);
		}
	} else if (change == ChangeType::MaxCount) {
		int allow = Core::App().settings().notificationsCount();
		for (int i = _notifications.size(); i != 0;) {
			const auto &notification = _notifications[--i];
			if (notification->isUnlinked()) continue;
			if (--allow < 0) {
				notification->unlinkHistory();
			}
		}
		if (allow > 0) {
			for (int i = 0; i != allow; ++i) {
				showNextFromQueue();
			}
		}
	} else if ((change == ChangeType::DemoIsShown)
			|| (change == ChangeType::DemoIsHidden)) {
		_demoIsShown = (change == ChangeType::DemoIsShown);
		_demoMasterOpacity.start(
			[=] { demoMasterOpacityCallback(); },
			_demoIsShown ? 1. : 0.,
			_demoIsShown ? 0. : 1.,
			st::notifyFastAnim);
	}
}

void Manager::demoMasterOpacityCallback() {
	for (const auto &notification : _notifications) {
		notification->updateOpacity();
	}
	if (_hideAll) {
		_hideAll->updateOpacity();
	}
}

float64 Manager::demoMasterOpacity() const {
	return _demoMasterOpacity.value(_demoIsShown ? 0. : 1.);
}

void Manager::checkLastInput() {
	auto replying = hasReplyingNotification();
	auto waiting = false;
	const auto lastInputTime = base::Platform::LastUserInputTimeSupported()
		? std::make_optional(Core::App().lastNonIdleTime())
		: std::nullopt;
	for (const auto &notification : _notifications) {
		if (!notification->checkLastInput(replying, lastInputTime)) {
			waiting = true;
		}
	}
	if (waiting) {
		_inputCheckTimer.callOnce(300);
	}
}

void Manager::startAllHiding() {
	if (!hasReplyingNotification()) {
		for (const auto &notification : _notifications) {
			notification->startHiding();
		}
		if (_hideAll && _hideAllNeeded && _queuedNotifications.size() < 2) {
			_hideAll->startHiding();
		}
	}
}

void Manager::stopAllHiding() {
	for (const auto &notification : _notifications) {
		notification->stopHiding();
	}
	if (_hideAll && _hideAllNeeded) {
		_hideAll->stopHiding();
	}
}

void Manager::showNextFromQueue() {
	if (!QGuiApplication::primaryScreen()) {
		// Creating a window without screens is a Qt fatal error.
		return;
	}
	auto guard = gsl::finally([this] {
		if (_positionsOutdated) {
			moveWidgets();
		}
	});
	if (_queuedNotifications.empty()) {
		return;
	}
	int count = Core::App().settings().notificationsCount();
	for (const auto &notification : _notifications) {
		if (notification->isUnlinked()) continue;
		--count;
	}
	if (count <= 0) {
		return;
	}

	auto startPosition = notificationStartPosition();
	auto startShift = st::notifyDeltaX;
	auto shiftDirection = notificationShiftDirection();
	do {
		auto queued = _queuedNotifications.front();
		_queuedNotifications.pop_front();

		subscribeToSession(&queued.history->session());
		_notifications.push_back(std::make_unique<Notification>(
			this,
			queued.history,
			queued.topicRootId,
			queued.monoforumPeerId,
			queued.peer,
			queued.author,
			queued.item,
			queued.reaction,
			queued.forwardedCount,
			queued.fromScheduled,
			startPosition,
			startShift,
			shiftDirection));
		--count;
	} while (count > 0 && !_queuedNotifications.empty());

	_positionsOutdated = true;
	checkLastInput();
}

void Manager::subscribeToSession(not_null<Main::Session*> session) {
	auto i = _subscriptions.find(session);
	if (i == _subscriptions.end()) {
		i = _subscriptions.emplace(session).first;
		session->account().sessionChanges(
		) | rpl::on_next([=] {
			_subscriptions.remove(session);
		}, i->second.lifetime);
	} else if (i->second.subscription) {
		return;
	}
	session->downloaderTaskFinished(
	) | rpl::on_next([=] {
		auto found = false;
		for (const auto &notification : _notifications) {
			if (const auto history = notification->maybeHistory()) {
				if (&history->session() == session) {
					notification->updatePeerPhoto();
					found = true;
				}
			}
		}
		if (!found) {
			_subscriptions[session].subscription.destroy();
		}
	}, i->second.subscription);
}

void Manager::moveWidgets() {
	auto shift = st::notifyDeltaX;
	int lastShift = 0, lastShiftCurrent = 0, count = 0;
	for (int i = _notifications.size(); i != 0;) {
		const auto &notification = _notifications[--i];
		if (notification->isUnlinked()) continue;

		notification->changeShift(shift);
		shift += notification->cardHeight() + st::notifyDeltaY;

		lastShiftCurrent = notification->currentShift();
		lastShift = shift;

		++count;
	}

	if (count > 1 || !_queuedNotifications.empty()) {
		if (!_hideAll) {
			_hideAll = std::make_unique<HideAllButton>(this, notificationStartPosition(), lastShiftCurrent, notificationShiftDirection());
		}
		_hideAll->changeShift(lastShift);
		_hideAll->stopHiding();
		_hideAllNeeded = true;
	} else if (_hideAll && base::take(_hideAllNeeded)) {
		_hideAll->startHidingFast();
	}
}

void Manager::changeNotificationHeight(Notification *notification, int newHeight) {
	auto deltaHeight = newHeight - notification->cardHeight();
	if (!deltaHeight) return;

	notification->setCardHeight(newHeight);
	auto it = std::find_if(_notifications.cbegin(), _notifications.cend(), [notification](auto &item) {
		return (item.get() == notification);
	});
	if (it != _notifications.cend()) {
		for (auto i = _notifications.cbegin(); i != it; ++i) {
			auto &notification = *i;
			if (notification->isUnlinked()) continue;

			notification->addToShift(deltaHeight);
		}
		if (_hideAll) {
			_hideAll->addToShift(deltaHeight);
		}
	}
}

void Manager::unlinkFromShown(Notification *remove) {
	if (remove) {
		if (remove->unlinkHistory()) {
			_positionsOutdated = true;
		}
	}
	showNextFromQueue();
}

void Manager::removeWidget(internal::Widget *remove) {
	if (remove == _hideAll.get()) {
		_hideAll.reset();
		_hideAllNeeded = false;
	} else if (remove) {
		const auto it = ranges::find(
			_notifications,
			remove,
			&std::unique_ptr<Notification>::get);
		if (it != end(_notifications)) {
			_notifications.erase(it);
			_positionsOutdated = true;
		}
	}
	showNextFromQueue();
}

void Manager::doShowNotification(NotificationFields &&fields) {
	_queuedNotifications.emplace_back(std::move(fields));
	showNextFromQueue();
}

void Manager::doClearAll() {
	_queuedNotifications.clear();
	for (const auto &notification : _notifications) {
		notification->unlinkHistory();
	}
	showNextFromQueue();
}

void Manager::doClearAllFast() {
	_queuedNotifications.clear();
	base::take(_notifications);
	base::take(_hideAll);
}

void Manager::doClearFromTopic(not_null<Data::ForumTopic*> topic) {
	const auto history = topic->history();
	const auto topicRootId = topic->rootId();
	for (auto i = _queuedNotifications.begin(); i != _queuedNotifications.cend();) {
		if (i->history == history && i->topicRootId == topicRootId) {
			i = _queuedNotifications.erase(i);
		} else {
			++i;
		}
	}
	for (const auto &notification : _notifications) {
		if (notification->unlinkHistory(history, topicRootId, PeerId())) {
			_positionsOutdated = true;
		}
	}
	showNextFromQueue();
}

void Manager::doClearFromSublist(not_null<Data::SavedSublist*> sublist) {
	const auto history = sublist->owningHistory();
	const auto sublistPeerId = SublistContextId(sublist).monoforumPeerId;
	for (auto i = _queuedNotifications.begin(); i != _queuedNotifications.cend();) {
		if (i->history == history && i->monoforumPeerId == sublistPeerId) {
			i = _queuedNotifications.erase(i);
		} else {
			++i;
		}
	}
	for (const auto &notification : _notifications) {
		if (notification->unlinkHistory(history, MsgId(), sublistPeerId)) {
			_positionsOutdated = true;
		}
	}
	showNextFromQueue();
}

void Manager::doClearFromHistory(not_null<History*> history) {
	for (auto i = _queuedNotifications.begin(); i != _queuedNotifications.cend();) {
		if (i->history == history) {
			i = _queuedNotifications.erase(i);
		} else {
			++i;
		}
	}
	for (const auto &notification : _notifications) {
		if (notification->unlinkHistory(history)) {
			_positionsOutdated = true;
		}
	}
	showNextFromQueue();
}

void Manager::doClearFromSession(not_null<Main::Session*> session) {
	for (auto i = _queuedNotifications.begin(); i != _queuedNotifications.cend();) {
		if (&i->history->session() == session) {
			i = _queuedNotifications.erase(i);
		} else {
			++i;
		}
	}
	for (const auto &notification : _notifications) {
		if (notification->unlinkSession(session)) {
			_positionsOutdated = true;
		}
	}
	showNextFromQueue();
}

void Manager::doClearFromItem(not_null<HistoryItem*> item) {
	_queuedNotifications.erase(std::remove_if(_queuedNotifications.begin(), _queuedNotifications.end(), [&](auto &queued) {
		return (queued.item == item);
	}), _queuedNotifications.cend());

	auto showNext = false;
	for (const auto &notification : _notifications) {
		if (notification->unlinkItem(item)) {
			showNext = true;
		}
	}
	if (showNext) {
		// This call invalidates _notifications iterators.
		showNextFromQueue();
	}
}

bool Manager::doSkipToast() const {
	return Platform::Notifications::SkipToastForCustom();
}

void Manager::doMaybePlaySound(Fn<void()> playSound) {
	Platform::Notifications::MaybePlaySoundForCustom(std::move(playSound));
}

void Manager::doMaybeFlashBounce(Fn<void()> flashBounce) {
	Platform::Notifications::MaybeFlashBounceForCustom(std::move(flashBounce));
}

void Manager::doUpdateAll() {
	const auto locked = Core::App().passcodeLocked();
	auto unlinked = false;
	for (const auto &notification : _notifications) {
		if (locked
			&& (notification->isReplying() || notification->isUnlinked())) {
			notification->hide();
			if (notification->unlinkHistory()) {
				unlinked = true;
			}
		} else {
			notification->updateNotifyDisplay();
		}
	}
	if (unlinked) {
		_positionsOutdated = true;
		showNextFromQueue();
	}
}

Manager::~Manager() {
	clearAllFast();
}

namespace internal {

Widget::Widget(
	not_null<Manager*> manager,
	QPoint startPosition,
	int shift,
	Direction shiftDirection)
: _manager(manager)
, _startPosition(startPosition)
, _direction(shiftDirection)
, _shift(shift)
, _shiftAnimation([=](crl::time now) {
	return shiftAnimationCallback(now);
}) {
	setWindowOpacity(0.);

	setWindowFlags(Qt::WindowFlags(Qt::FramelessWindowHint)
		| Qt::WindowStaysOnTopHint
		| Qt::BypassWindowManagerHint
		| Qt::NoDropShadowWindowHint
		| Qt::Tool);
	setAttribute(Qt::WA_MacAlwaysShowToolWindow);
	setAttribute(Qt::WA_NoSystemBackground);
	setAttribute(Qt::WA_TranslucentBackground);

	Ui::Platform::InitOnTopPanel(this);

	_a_opacity.start([this] { opacityAnimationCallback(); }, 0., 1., st::notifyFastAnim);
	slideTo(0.);
}

void Widget::slideTo(float64 away) {
	const auto from = _slide.value(_slideAway);
	_slideAway = away;
	_slide.start(
		[=] { moveByShift(); },
		from,
		away,
		st::notifyMoveAnim,
		away ? anim::easeInCubic : anim::easeOutCubic);
}

void Widget::opacityAnimationCallback() {
	updateOpacity();
	update();
	if (!_a_opacity.animating() && _hiding) {
		if (underMouse()) {
			// The notification is leaving from under the cursor, but in such case leave hook is not
			// triggered automatically. But we still want the manager to start hiding notifications
			// (see #28813).
			manager()->startAllHiding();
		}
		manager()->removeWidget(this);  // Deletes `this`
	}
}

bool Widget::shiftAnimationCallback(crl::time now) {
	if (anim::Disabled()) {
		now += st::notifyMoveAnim;
	}
	const auto dt = (now - _shiftAnimation.started())
		/ float64(st::notifyMoveAnim);
	if (dt >= 1.) {
		_shift.finish();
	} else {
		_shift.update(dt, anim::easeOutCubic);
	}
	moveByShift();
	return (dt < 1.);
}

void Widget::hideSlow() {
	if (anim::Disabled()) {
		_hiding = true;
		base::call_delayed(
			st::notifySlowHide,
			this,
			[=, guard = _hidingDelayed.make_guard()] {
				if (guard && _hiding) {
					hideFast();
				}
			});
	} else {
		hideAnimated(st::notifySlowHide, anim::easeInCirc);
	}
}

void Widget::hideFast() {
	slideTo(1.);
	hideAnimated(st::notifyFastAnim, anim::linear);
}

void Widget::hideStop() {
	if (_hiding) {
		_hiding = false;
		_hidingDelayed = {};
		if (_slideAway) {
			slideTo(0.);
		}
		_a_opacity.start([this] { opacityAnimationCallback(); }, 0., 1., st::notifyFastAnim);
	}
}

void Widget::hideAnimated(float64 duration, const anim::transition &func) {
	_hiding = true;
	// Stop the previous animation so as to make sure that the notification
	// is fully restored before hiding it again.
	// Relates to https://github.com/telegramdesktop/tdesktop/issues/28811.
	_a_opacity.stop();
	_a_opacity.start([this] { opacityAnimationCallback(); }, 1., 0., duration, func);
}

void Widget::updateOpacity() {
	setWindowOpacity(_a_opacity.value(_hiding ? 0. : 1.) * _manager->demoMasterOpacity());
}

void Widget::changeShift(int top) {
	_shift.start(top);
	_shiftAnimation.start();
}

void Widget::updatePosition(QPoint startPosition, Direction shiftDirection) {
	_startPosition = startPosition;
	_direction = shiftDirection;
	cardPlaceChanged();
	moveByShift();
	update();
}

QRect Widget::cardRect() const {
	const auto shadow = Ayra::NotifyShadow();
	const auto top = (_direction == Direction::Up)
		? (height() - shadow - _cardHeight)
		: shadow;
	return QRect(shadow, top, width() - 2 * shadow, _cardHeight);
}

void Widget::setCardHeight(int height) {
	_cardHeight = height;
	cardUpdated();
	update();
}

void Widget::setCardSize(int width, int height, int reserve) {
	const auto shadow = Ayra::NotifyShadow();
	_cardHeight = height;
	setFixedSize(
		width + 2 * shadow,
		std::max(height, reserve) + 2 * shadow);
	moveByShift();
	cardUpdated();
	update();
}

void Widget::addToShift(int add) {
	_shift.add(add);
	moveByShift();
}

void Widget::moveByShift() {
	const auto position = computePosition();
	if (pos() != position) {
		move(position);
	}
}

QPoint Widget::computePosition() const {
	const auto shadow = Ayra::NotifyShadow();
	const auto shift = int(base::SafeRound(_shift.current()));
	const auto away = _slide.value(_slideAway);
	const auto slide = QPointF(SlideShift()) * away;
	const auto top = (_direction == Direction::Up)
		? (-shift - height() + shadow)
		: (shift - shadow);
	return _startPosition
		+ QPoint(-shadow, top)
		+ QPoint(
			int(base::SafeRound(slide.x())),
			int(base::SafeRound(slide.y())));
}

Notification::Notification(
	not_null<Manager*> manager,
	not_null<History*> history,
	MsgId topicRootId,
	PeerId monoforumPeerId,
	not_null<PeerData*> peer,
	const QString &author,
	HistoryItem *item,
	const Data::ReactionId &reaction,
	int forwardedCount,
	bool fromScheduled,
	QPoint startPosition,
	int shift,
	Direction shiftDirection)
: Widget(manager, startPosition, shift, shiftDirection)
, _peer(peer)
, _started(crl::now())
, _history(history)
, _topic(history->peer->forumTopicFor(topicRootId))
, _topicRootId(topicRootId)
, _sublist(history->peer->monoforumSublistFor(monoforumPeerId))
, _monoforumPeerId(monoforumPeerId)
, _userpicView(_peer->userpicPaintingPeer()->createUserpicView())
, _author(author)
, _reaction(reaction)
, _item(item)
, _forwardedCount(forwardedCount)
, _fromScheduled(fromScheduled) {
	setCursor(style::cur_pointer);

	const auto date = (item && reaction.empty())
		? base::unixtime::parse(item->date())
		: QDateTime::currentDateTime();
	_time = QLocale().toString(date.time(), QLocale::ShortFormat);

	createButtons();

	if (_topic) {
		_topic->destroyed(
		) | rpl::on_next([=] {
			unlinkHistory();
		}, lifetime());
	}

	_baseHeight = st::notifyMinHeight;
	setCardSize(NotifyWidth(), _baseHeight, _baseHeight + expandedMax());

	_userpicLoaded = !Ui::PeerUserpicLoading(_userpicView);
	updateNotifyDisplay();

	_hideTimer.setSingleShot(true);
	connect(&_hideTimer, &QTimer::timeout, [=] { startHiding(); });

	Lang::Updated(
	) | rpl::on_next([=] {
		update();
	}, lifetime());

	style::PaletteChanged(
	) | rpl::on_next([=] {
		updateNotifyDisplay();
	}, lifetime());

	show();

	if (AyraSettings::getInstance().streamerMode()) {
		AyraFeatures::StreamerMode::hideWidgetWindow(this);
	}
}

void Notification::createButtons() {
	const auto paintButton = [=](
			not_null<Ui::AbstractButton*> button,
			bool main,
			Fn<QString()> text) {
		button->paintRequest() | rpl::on_next([=] {
			auto p = QPainter(button);
			auto hq = PainterHighQualityEnabler(p);
			const auto colors = Ayra::NotifyPalette();
			const auto over = button->isOver();
			p.setOpacity(actionsOpacity());
			p.setPen(Qt::NoPen);
			p.setBrush(main
				? (over ? colors.accentOver : colors.accent)
				: (over ? colors.softOver : colors.soft));
			p.drawRoundedRect(
				button->rect(),
				st::notifyActionRadius,
				st::notifyActionRadius);
			p.setPen(main ? colors.onAccent : colors.name);
			p.setFont(st::semiboldFont);
			p.drawText(
				button->rect(),
				st::semiboldFont->elided(
					text(),
					button->width() - 2 * st::notifyActionSkip),
				style::al_center);
		}, button->lifetime());
	};

	_close.create(this);
	const auto close = _close.data();
	close->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(close);
		auto hq = PainterHighQualityEnabler(p);
		const auto colors = Ayra::NotifyPalette();
		p.setOpacity(closeOpacity());
		if (close->isOver()) {
			p.setPen(Qt::NoPen);
			p.setBrush(colors.soft);
			p.drawRoundedRect(
				close->rect(),
				st::notifySendRadius,
				st::notifySendRadius);
		}
		PaintCross(
			p,
			QRectF(close->rect()),
			close->isOver() ? colors.name : colors.text);
	}, close->lifetime());
	close->setClickedCallback([=] {
		unlinkHistoryInManager();
	});
	close->setAcceptBoth(true);
	close->setAccessibleName(tr::lng_close(tr::now));

	_reply.create(this);
	paintButton(_reply.data(), true, [] {
		return tr::lng_notification_reply(tr::now);
	});
	_reply->setClickedCallback([=] {
		showReplyField();
	});
	_reply->setAccessibleName(tr::lng_notification_reply(tr::now));

	_markRead.create(this);
	paintButton(_markRead.data(), false, [] {
		return tr::lng_context_mark_read(tr::now);
	});
	_markRead->setClickedCallback([=] {
		markAsRead();
	});
	_markRead->setAccessibleName(tr::lng_context_mark_read(tr::now));

	_close->hide();
	_reply->hide();
	_markRead->hide();
}

int Notification::replyBoxHeight() const {
	const auto &padding = st::notifyFieldPadding;
	return _replyArea
		? (padding.top() + _replyArea->height() + padding.bottom())
		: 0;
}

int Notification::expandedTarget() const {
	return _replyArea
		? (st::notifyRowSkip + replyBoxHeight())
		: (_hovered && (canReply() || canMarkAsRead()))
		? (st::notifyRowSkip + st::notifyActionHeight)
		: 0;
}

int Notification::expandedMax() const {
	const auto &padding = st::notifyFieldPadding;
	return st::notifyRowSkip
		+ padding.top()
		+ st::notifyReplyArea.heightMax
		+ padding.bottom();
}

QRect Notification::rowRect(int height) const {
	const auto card = cardRect();
	const auto skip = st::notifyPhotoPos.x();
	const auto top = (direction() == Direction::Up)
		? (card.y() + card.height() - st::notifyPhotoPos.y() - height)
		: (card.y()
			+ _baseHeight
			- st::notifyPhotoPos.y()
			+ st::notifyRowSkip);
	return QRect(card.x() + skip, top, card.width() - 2 * skip, height);
}

float64 Notification::actionsOpacity() const {
	if (_replyArea) {
		return 0.;
	}
	const auto full = st::notifyRowSkip + st::notifyActionHeight;
	const auto shown = (cardHeight() - _baseHeight) / float64(full);
	return std::clamp((shown - 0.4) / 0.6, 0., 1.);
}

float64 Notification::closeOpacity() const {
	return _hoverAnimation.value((_hovered || _replyArea) ? 1. : 0.);
}

void Notification::refreshExpanded(anim::type animated) {
	const auto to = expandedTarget();
	if (_expandTo == to && animated == anim::type::normal) {
		return;
	}
	const auto from = _expandAnimation.value(_expandTo);
	_expandTo = to;
	if (animated == anim::type::instant) {
		_expandAnimation.stop();
	} else {
		_expandAnimation.start(
			[=] { expandCallback(); },
			from,
			to,
			st::notifyExpandAnim,
			anim::easeOutCubic);
	}
	expandCallback();
}

void Notification::expandCallback() {
	manager()->changeNotificationHeight(
		this,
		_baseHeight + int(base::SafeRound(_expandAnimation.value(_expandTo))));
	updateChildren();
	update();
}

void Notification::cardUpdated() {
	updateChildren();
}

void Notification::cardPlaceChanged() {
	if (NotifyWidth() != cardRect().width()) {
		setCardSize(
			NotifyWidth(),
			cardHeight(),
			_baseHeight + expandedMax());
		updateNotifyDisplay();
	}
	updateChildren();
}

void Notification::updateChildren() {
	if (!_close || !_reply || !_markRead) {
		return;
	}
	const auto card = cardRect();
	const auto close = closeOpacity();
	_close->setGeometry(
		card.x() + card.width() - st::notifyCloseSkip - st::notifyCloseSize,
		card.y() + st::notifyCloseSkip,
		st::notifyCloseSize,
		st::notifyCloseSize);
	_close->setVisible(close > 0.);
	_close->update();

	const auto opacity = actionsOpacity();
	const auto reply = canReply();
	const auto read = canMarkAsRead();
	const auto row = rowRect(st::notifyActionHeight);
	const auto half = (row.width() - st::notifyActionSkip) / 2;
	if (reply) {
		_reply->setGeometry(
			row.x(),
			row.y(),
			read ? half : row.width(),
			row.height());
	}
	if (read) {
		const auto width = reply ? half : row.width();
		_markRead->setGeometry(
			row.x() + row.width() - width,
			row.y(),
			width,
			row.height());
	}
	_reply->setVisible(reply && opacity > 0.);
	_markRead->setVisible(read && opacity > 0.);
	_reply->update();
	_markRead->update();

	if (_replyArea && _replySend) {
		const auto &padding = st::notifyFieldPadding;
		const auto box = rowRect(replyBoxHeight());
		_replyArea->move(box.x() + padding.left(), box.y() + padding.top());
		_replySend->setGeometry(
			box.x() + box.width() - padding.right() - st::notifySendSize,
			box.y() + box.height() - padding.right() - st::notifySendSize,
			st::notifySendSize,
			st::notifySendSize);
	}
}

bool Notification::checkLastInput(
		bool hasReplyingNotifications,
		std::optional<crl::time> lastInputTime) {
	if (!_waitingForInput) return true;

	using namespace Platform::Notifications;
	const auto waitForUserInput = WaitForInputForCustom()
		&& lastInputTime.has_value()
		&& (*lastInputTime <= _started);

	if (!waitForUserInput) {
		_waitingForInput = false;
		if (!hasReplyingNotifications) {
			_hideTimer.start(st::notifyWaitLongHide);
		}
		return true;
	}
	return false;
}

void Notification::replyCancel() {
	unlinkHistoryInManager();
}

void Notification::paintEvent(QPaintEvent *e) {
	repaintText();

	Painter p(this);
	const auto card = cardRect();
	const auto colors = Ayra::NotifyPalette();
	Ayra::PaintNotifyCard(p, card, st::notifyRadius);
	p.drawImage(card.topLeft(), _cache);

	const auto close = closeOpacity();
	if (close < 1.) {
		p.setOpacity(1. - close);
		p.setFont(st::dialogsDateFont);
		p.setPen(colors.text);
		p.drawText(
			(card.x()
				+ card.width()
				- st::notifyPhotoPos.x()
				- st::dialogsDateFont->width(_time)),
			(card.y()
				+ st::notifyTextTop
				+ st::notifyNameStyle.font->ascent),
			_time);
		p.setOpacity(1.);
	}

	if (_replyArea) {
		auto hq = PainterHighQualityEnabler(p);
		const auto line = style::ConvertScaleExact(1.5);
		const auto half = line / 2.;
		p.setPen(QPen(colors.accent, line));
		p.setBrush(colors.field);
		p.drawRoundedRect(
			QRectF(rowRect(replyBoxHeight())).marginsRemoved(
				{ half, half, half, half }),
			st::notifyFieldRadius,
			st::notifyFieldRadius);
	}
}

void Notification::customEmojiCallback() {
	if (_textsRepaintScheduled) {
		return;
	}
	_textsRepaintScheduled = true;
	crl::on_main(this, [=] { repaintText(); });
}

void Notification::repaintText() {
	if (!_textsRepaintScheduled) {
		return;
	}
	_textsRepaintScheduled = false;
	if (_cache.isNull()) {
		return;
	}
	Painter p(&_cache);
	const auto adjusted = Ui::Text::AdjustCustomEmojiSize(st::emojiSize);
	const auto skip = (adjusted - st::emojiSize + 1) / 2;
	const auto margin = QMargins{ skip, skip, skip, skip };
	p.setCompositionMode(QPainter::CompositionMode_Clear);
	p.fillRect(_titleRect.marginsAdded(margin), Qt::transparent);
	if (!_textCache.isEmpty()) {
		p.fillRect(_textRect.marginsAdded(margin), Qt::transparent);
	}
	p.setCompositionMode(QPainter::CompositionMode_SourceOver);
	paintTitle(p);
	if (!_textCache.isEmpty()) {
		paintText(p);
	}
	update();
}

void Notification::paintTitle(Painter &p) {
	p.setPen(Ayra::NotifyPalette().name);
	p.setFont(st::notifyNameStyle.font);
	_titleCache.draw(p, {
		.position = _titleRect.topLeft(),
		.availableWidth = _titleRect.width(),
		.palette = &st::dialogsTextPalette,
		.spoiler = Ui::Text::DefaultSpoilerCache(),
		.pausedEmoji = On(PowerSaving::kEmojiChat),
		.pausedSpoiler = On(PowerSaving::kChatSpoiler),
		.elisionLines = 1,
	});
}

void Notification::paintText(Painter &p) {
	p.setPen(Ayra::NotifyPalette().text);
	p.setFont(st::notifyTextStyle.font);
	_textCache.draw(p, {
		.position = _textRect.topLeft(),
		.availableWidth = _textRect.width(),
		.palette = &st::dialogsTextPalette,
		.spoiler = Ui::Text::DefaultSpoilerCache(),
		.pausedEmoji = On(PowerSaving::kEmojiChat),
		.pausedSpoiler = On(PowerSaving::kChatSpoiler),
		.elisionLines = 2,
	});
}

void Notification::updateNotifyDisplay() {
	if (!_history || (!_item && _forwardedCount < 2)) {
		return;
	}

	const auto options = manager()->getNotificationOptions(
		_item,
		(_reaction.empty()
			? Data::ItemNotificationType::Message
			: Data::ItemNotificationType::Reaction));
	_hideReplyButton = options.hideReplyButton;
	_hideMarkAsRead = options.hideMarkAsRead;
	prepareThumbnail(!options.hideMessageText && !options.hideNameAndPhoto);

	const auto w = NotifyWidth();
	const auto textLeft = st::notifyPhotoPos.x()
		+ st::notifyPhotoSize
		+ st::notifyTextLeft;
	const auto itemWidth = w
		- textLeft
		- st::notifyPhotoPos.x()
		- (_hasThumbnail ? (st::notifyThumbSize + st::notifyTextLeft) : 0);
	const auto lineHeight = st::notifyTextStyle.lineHeight;
	auto lines = 1;
	auto img = QImage(
		QSize(w, st::notifyMinHeight + 2 * st::notifyThumbSize)
			* style::DevicePixelRatio(),
		QImage::Format_ARGB32_Premultiplied);
	img.setDevicePixelRatio(style::DevicePixelRatio());
	img.fill(Qt::transparent);

	{
		Painter p(&img);
		if (!options.hideNameAndPhoto) {
			if (_fromScheduled && _history->peer->isSelf()) {
				Ui::EmptyUserpic::PaintSavedMessages(p, st::notifyPhotoPos.x(), st::notifyPhotoPos.y(), w, st::notifyPhotoSize);
				_userpicLoaded = true;
			} else if (_history->peer->isRepliesChat()) {
				Ui::EmptyUserpic::PaintRepliesMessages(p, st::notifyPhotoPos.x(), st::notifyPhotoPos.y(), w, st::notifyPhotoSize);
				_userpicLoaded = true;
			} else {
				_userpicView = _history->peer->createUserpicView();
				_history->peer->loadUserpic();
				_history->peer->paintUserpicLeft(p, _userpicView, st::notifyPhotoPos.x(), st::notifyPhotoPos.y(), w, st::notifyPhotoSize);
			}
		} else {
			p.drawPixmap(st::notifyPhotoPos.x(), st::notifyPhotoPos.y(), manager()->hiddenUserpicPlaceholder());
			_userpicLoaded = true;
		}

		if (_hasThumbnail) {
			paintThumbnail(p, w - st::notifyPhotoPos.x() - st::notifyThumbSize);
		}

		const auto nameHeight = st::notifyNameStyle.font->height;
		const auto nameRight = std::max(
			st::dialogsDateFont->width(_time),
			st::notifyCloseSize) + st::notifyActionSkip;
		auto rectForName = QRect(
			textLeft,
			st::notifyTextTop,
			w - textLeft - st::notifyPhotoPos.x() - nameRight,
			nameHeight);
		const auto reminder = _fromScheduled && _history->peer->isSelf();
		if (!options.hideNameAndPhoto) {
			if (_fromScheduled) {
				static const auto emoji = Ui::Emoji::Find(QString::fromUtf8("\xF0\x9F\x93\x85"));
				const auto size = Ui::Emoji::GetSizeNormal()
					/ style::DevicePixelRatio();
				const auto top = rectForName.top() + (nameHeight - size) / 2;
				Ui::Emoji::Draw(p, emoji, Ui::Emoji::GetSizeNormal(), rectForName.left(), top);
				rectForName.setLeft(rectForName.left() + size + st::notifyNameStyle.font->spacew);
			}
			const auto chatTypeIcon = _topic
				? nullptr
				: Dialogs::Ui::ChatTypeIcon(_history->peer);
			if (chatTypeIcon) {
				chatTypeIcon->paint(p, rectForName.topLeft(), w);
				rectForName.setLeft(rectForName.left()
					+ chatTypeIcon->width()
					+ st::dialogsChatTypeSkip);
			}
		}

		const auto composeText = !options.hideMessageText
			|| (!_reaction.empty() && !options.hideNameAndPhoto);
		if (composeText) {
			auto old = base::take(_textCache);
			_textCache = Ui::Text::String(itemWidth);
			const auto text = !_reaction.empty()
				? (!_author.isEmpty()
					? Ui::Text::Colorized(_author).append(' ')
					: TextWithEntities()
				).append(Manager::ComposeReactionNotification(
					_item,
					_reaction,
					options.hideMessageText))
				: _item
				? _item->toPreview({
					.hideSender = reminder,
					.generateImages = false,
					.spoilerLoginCode = options.spoilerLoginCode,
				}).text
				: ((!_author.isEmpty()
						? Ui::Text::Colorized(_author)
						: TextWithEntities()
					).append(_forwardedCount > 1
						? ('\n' + tr::lng_forward_messages(
							tr::now,
							lt_count,
							_forwardedCount))
						: QString()));
			const auto options = TextParseOptions{
				(TextParseColorized
					| TextParseMarkdown
					| (_forwardedCount > 1 ? TextParseMultiline : 0)),
				0,
				0,
				Qt::LayoutDirectionAuto,
			};
			const auto context = Core::TextContext({
				.session = &_history->session(),
				.repaint = [=] { customEmojiCallback(); },
			});
			_textCache.setMarkedText(
				st::notifyTextStyle,
				text,
				options,
				context);
			if (_textCache.countHeight(itemWidth) > lineHeight) {
				lines = 2;
			}
			_textRect = QRect(
				textLeft,
				st::notifyItemTop,
				itemWidth,
				lines * lineHeight);
			paintText(p);
		} else {
			_textCache = Ui::Text::String();
			_textRect = QRect(
				textLeft,
				st::notifyItemTop,
				itemWidth,
				lineHeight);
			const auto &font = st::notifyTextStyle.font;
			p.setFont(font);
			p.setPen(Ayra::NotifyPalette().accent);
			p.drawText(
				textLeft,
				(st::notifyItemTop
					+ (lineHeight - font->height) / 2
					+ font->ascent),
				font->elided(
					tr::lng_notification_preview(tr::now),
					itemWidth));
		}

		const auto topicWithChat = [&]() -> TextWithEntities {
			const auto name = st::wrap_rtl(_history->peer->name());
			return _topic
				? _topic->titleWithIcon().append(u" ("_q + name + ')')
				: TextWithEntities{ name };
		};
		auto title = options.hideNameAndPhoto
			? TextWithEntities{ u"AyraGram Desktop"_q }
			: reminder
			? tr::lng_notification_reminder(tr::now, tr::marked)
			: topicWithChat();
		const auto fullTitle = manager()->addTargetAccountName(
			std::move(title),
			&_history->session());
		const auto context = Core::TextContext({
			.session = &_history->session(),
			.repaint = [=] { customEmojiCallback(); },
		});
		_titleCache.setMarkedText(
			st::notifyNameStyle,
			fullTitle,
			Ui::NameTextOptions(),
			context);
		_titleRect = rectForName;
		paintTitle(p);
	}

	_cache = std::move(img);

	const auto bottom = std::max({
		st::notifyPhotoPos.y() + st::notifyPhotoSize,
		st::notifyItemTop + lines * lineHeight,
		_hasThumbnail ? (st::notifyThumbTop + st::notifyThumbSize) : 0,
	});
	const auto height = bottom + st::notifyPhotoPos.y();
	if (_baseHeight != height) {
		const auto was = cardHeight();
		const auto now = was + height - _baseHeight;
		_baseHeight = height;
		setCardSize(w, was, _baseHeight + expandedMax());
		manager()->changeNotificationHeight(this, now);
	}
	refreshExpanded();
	updateChildren();
	update();
}

void Notification::updatePeerPhoto() {
	const auto userpicReady = !_userpicLoaded && [&] {
		_userpicView = _peer->createUserpicView();
		return !Ui::PeerUserpicLoading(_userpicView);
	}();
	const auto thumbnailWaiting = _hasThumbnail && !_thumbnailLoaded;
	if (!userpicReady && !thumbnailWaiting) {
		return;
	} else if (userpicReady) {
		_userpicLoaded = true;
	}
	updateNotifyDisplay();
	if (_userpicLoaded) {
		_userpicView = {};
	}
}

void Notification::prepareThumbnail(bool allowed) {
	const auto media = (allowed && _item && _reaction.empty())
		? _item->media()
		: nullptr;
	const auto show = media
		&& !media->webpage()
		&& !media->hasSpoiler()
		&& !media->ttlSeconds()
		&& !_item->isMediaSensitive();
	const auto photo = show ? media->photo() : nullptr;
	const auto document = (show && !photo) ? media->document() : nullptr;
	const auto video = document
		&& !document->sticker()
		&& (document->isVideoFile()
			|| document->isAnimation()
			|| document->isVideoMessage())
		&& document->hasThumbnail();
	_hasThumbnail = photo || video;
	if (!_hasThumbnail) {
		_thumbPhoto = nullptr;
		_thumbDocument = nullptr;
	} else if (photo) {
		if (!_thumbPhoto || _thumbPhoto->owner() != photo) {
			_thumbPhoto = photo->createMediaView();
			_thumbnailLoaded = false;
			photo->load(Data::PhotoSize::Thumbnail, _item->fullId());
		}
		_thumbDocument = nullptr;
	} else {
		if (!_thumbDocument || _thumbDocument->owner() != document) {
			_thumbDocument = document->createMediaView();
			_thumbnailLoaded = false;
			document->loadThumbnail(_item->fullId());
		}
		_thumbPhoto = nullptr;
	}
}

QImage Notification::thumbnailImage() {
	const auto good = _thumbPhoto
		? _thumbPhoto->image(Data::PhotoSize::Thumbnail)
		: _thumbDocument
		? _thumbDocument->thumbnail()
		: nullptr;
	if (good) {
		_thumbnailLoaded = true;
		return good->original();
	}
	const auto small = _thumbPhoto
		? _thumbPhoto->image(Data::PhotoSize::Small)
		: nullptr;
	const auto blurred = _thumbPhoto
		? _thumbPhoto->thumbnailInline()
		: _thumbDocument
		? _thumbDocument->thumbnailInline()
		: nullptr;
	return small
		? small->original()
		: blurred
		? Images::Blur(blurred->original())
		: QImage();
}

void Notification::paintThumbnail(Painter &p, int left) {
	const auto size = st::notifyThumbSize;
	const auto to = QRect(left, st::notifyThumbTop, size, size);
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	const auto image = thumbnailImage();
	if (image.isNull()) {
		p.setBrush(Ayra::NotifyPalette().soft);
	} else {
		const auto side = std::min(image.width(), image.height());
		const auto full = size * style::DevicePixelRatio();
		const auto square = image.copy(
			(image.width() - side) / 2,
			(image.height() - side) / 2,
			side,
			side
		).scaled(
			full,
			full,
			Qt::IgnoreAspectRatio,
			Qt::SmoothTransformation);
		auto brush = QBrush(square);
		auto transform = QTransform::fromTranslate(to.x(), to.y());
		transform.scale(1. / style::DevicePixelRatio(), 1. / style::DevicePixelRatio());
		brush.setTransform(transform);
		p.setBrush(brush);
	}
	p.drawRoundedRect(to, st::notifyThumbRadius, st::notifyThumbRadius);
}

bool Notification::unlinkItem(HistoryItem *deleted) {
	auto unlink = (_item && _item == deleted);
	if (unlink) {
		_item = nullptr;
		unlinkHistory();
	}
	return unlink;
}

bool Notification::canReply() const {
	return !_hideReplyButton
		&& (_item != nullptr)
		&& !Core::App().passcodeLocked()
		&& (Core::App().settings().notifyView()
			<= Core::Settings::NotifyView::ShowPreview);
}

bool Notification::canMarkAsRead() const {
	return !_hideMarkAsRead
		&& (_item != nullptr)
		&& !Core::App().passcodeLocked();
}

void Notification::markAsRead() {
	if (!_history || !canMarkAsRead()) {
		return;
	}
	const auto thread = _topic
		? (Data::Thread*)_topic
		: _sublist
		? (Data::Thread*)_sublist
		: (Data::Thread*)_history;
	const auto weak = QPointer<Notification>(this);
	::MarkAsReadThread(thread);

	// Reading the chat could remove this notification already.
	if (weak && _history) {
		unlinkHistoryInManager();
	}
}

void Notification::unlinkHistoryInManager() {
	manager()->unlinkFromShown(this);
}

void Notification::setHovered(bool hovered) {
	if (_hovered == hovered) {
		return;
	}
	const auto from = closeOpacity();
	_hovered = hovered;
	const auto to = (_hovered || _replyArea) ? 1. : 0.;
	if (from != to) {
		_hoverAnimation.start([=] {
			updateChildren();
			update();
		}, from, to, st::notifyActionsDuration);
	}
	refreshExpanded();
}

void Notification::showReplyField() {
	if (!canReply()) {
		return;
	}
	raise();
	activateWindow();

	if (_replyArea) {
		_replyArea->setFocus();
		return;
	}
	stopHiding();

	_replyArea.create(
		this,
		st::notifyReplyArea,
		Ui::InputField::Mode::MultiLine,
		tr::lng_message_ph());
	_replyArea->resize(
		(cardRect().width()
			- 2 * st::notifyPhotoPos.x()
			- st::notifyFieldPadding.left()
			- st::notifyFieldPadding.right()
			- st::notifySendSize
			- st::notifyFieldPadding.right()),
		st::notifyReplyArea.heightMin);
	_replyArea->show();
	_replyArea->setFocus();
	_replyArea->setMaxLength(
		Data::PremiumLimits(&_item->history()->session()).messageLengthCurrent());
	_replyArea->setSubmitSettings(Ui::InputField::SubmitSettings::Both);
	const auto session = &_item->history()->session();
	InitMessageFieldHandlers({
		.session = session,
		.field = _replyArea.data(),
	});
	const auto peer = _item->history()->peer;
	Ui::Emoji::SuggestionsController::Init(
		this,
		_replyArea.data(),
		session,
		{
			.suggestCustomEmoji = true,
			.allowCustomWithoutPremium = [=](
					not_null<DocumentData*> emoji) {
				return Data::AllowEmojiWithoutPremium(peer, emoji);
			},
		});

	// Catch mouse press event to activate the window.
	QCoreApplication::instance()->installEventFilter(this);
	_replyArea->heightChanges(
	) | rpl::on_next([=] {
		refreshExpanded();
		updateChildren();
		update();
	}, _replyArea->lifetime());
	_replyArea->submits(
	) | rpl::on_next([=] { sendReply(); }, _replyArea->lifetime());
	_replyArea->cancelled(
	) | rpl::on_next([=] {
		replyCancel();
	}, _replyArea->lifetime());

	_replySend.create(this);
	const auto send = _replySend.data();
	send->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(send);
		auto hq = PainterHighQualityEnabler(p);
		const auto colors = Ayra::NotifyPalette();
		p.setPen(Qt::NoPen);
		p.setBrush(send->isOver() ? colors.accentOver : colors.accent);
		p.drawRoundedRect(
			send->rect(),
			st::notifySendRadius,
			st::notifySendRadius);
		PaintArrow(p, QRectF(send->rect()), colors.onAccent);
	}, send->lifetime());
	send->setAccessibleName(tr::lng_send_button(tr::now));
	send->show();
	send->setClickedCallback([=] { sendReply(); });

	refreshExpanded();
	updateChildren();
	update();
}

void Notification::sendReply() {
	if (!_history) return;

	manager()->notificationReplied(
		myId(),
		_replyArea->getTextWithAppliedMarkdown());

	manager()->startAllHiding();
}

Notifications::Manager::NotificationId Notification::myId() const {
	if (!_history) {
		return {};
	}
	return { .contextId = {
		.sessionId = _history->session().uniqueId(),
		.peerId = _history->peer->id,
		.topicRootId = _topicRootId,
	}, .msgId = _item ? _item->id : ShowAtUnreadMsgId };
}

bool Notification::unlinkHistory(
		History *history,
		MsgId topicRootId,
		PeerId monoforumPeerId) {
	const auto unlink = _history
		&& (history == _history || !history)
		&& (topicRootId == _topicRootId || !topicRootId)
		&& (monoforumPeerId == _monoforumPeerId || !monoforumPeerId);
	if (unlink) {
		_thumbPhoto = nullptr;
		_thumbDocument = nullptr;
		hideFast();
		_history = nullptr;
		_topic = nullptr;
		_item = nullptr;
	}
	return unlink;
}

bool Notification::unlinkSession(not_null<Main::Session*> session) {
	const auto unlink = _history && (&_history->session() == session);
	if (unlink) {
		// Custom emoji in title and text caches are owned by the session,
		// while the widget outlives it for the hide animation, so caches
		// must be destroyed right here. The already rendered _cache image
		// is still painted, so don't re-render it from the empty strings.
		_titleCache = Ui::Text::String();
		_textCache = Ui::Text::String();
		_textsRepaintScheduled = false;
		_thumbPhoto = nullptr;
		_thumbDocument = nullptr;
		hideFast();
		_history = nullptr;
		_topic = nullptr;
		_sublist = nullptr;
		_item = nullptr;
	}
	return unlink;
}

void Notification::enterEventHook(QEnterEvent *e) {
	if (!_history) {
		return;
	}
	manager()->stopAllHiding();
	setHovered(true);
}

void Notification::leaveEventHook(QEvent *e) {
	if (!_history) {
		return;
	}
	manager()->startAllHiding();
	setHovered(false);
}

void Notification::startHiding() {
	if (!_history) return;
	hideSlow();
}

void Notification::mousePressEvent(QMouseEvent *e) {
	if (!_history || !cardRect().contains(e->pos())) {
		return;
	}

	if (e->button() == Qt::RightButton) {
		unlinkHistoryInManager();
	} else {
		e->ignore();
		manager()->notificationActivated(myId(), {
			.allowNewWindow = true,
		});
	}
}

bool Notification::eventFilter(QObject *o, QEvent *e) {
	if (e->type() == QEvent::MouseButtonPress) {
		if (auto receiver = qobject_cast<QWidget*>(o)) {
			if (isAncestorOf(receiver)) {
				raise();
				activateWindow();
			}
		}
	}
	return false;
}

void Notification::stopHiding() {
	if (!_history) return;
	_hideTimer.stop();
	Widget::hideStop();
}

HideAllButton::HideAllButton(
	not_null<Manager*> manager,
	QPoint startPosition,
	int shift,
	Direction shiftDirection)
: Widget(manager, startPosition, shift, shiftDirection) {
	setCursor(style::cur_pointer);

	setCardSize(
		NotifyWidth(),
		st::notifyHideAllHeight,
		st::notifyHideAllHeight);

	style::PaletteChanged(
	) | rpl::on_next([=] {
		update();
	}, lifetime());

	show();

	if (AyraSettings::getInstance().streamerMode()) {
		AyraFeatures::StreamerMode::hideWidgetWindow(this);
	}
}

void HideAllButton::cardPlaceChanged() {
	if (NotifyWidth() != cardRect().width()) {
		setCardSize(
			NotifyWidth(),
			st::notifyHideAllHeight,
			st::notifyHideAllHeight);
	}
}

void HideAllButton::startHiding() {
	hideSlow();
}

void HideAllButton::startHidingFast() {
	hideFast();
}

void HideAllButton::stopHiding() {
	hideStop();
}

void HideAllButton::enterEventHook(QEnterEvent *e) {
	_mouseOver = true;
	_overAnimation.start(
		[=] { update(); },
		0.,
		1.,
		st::notifyActionsDuration);
}

void HideAllButton::leaveEventHook(QEvent *e) {
	_mouseOver = false;
	_overAnimation.start(
		[=] { update(); },
		1.,
		0.,
		st::notifyActionsDuration);
}

void HideAllButton::mousePressEvent(QMouseEvent *e) {
	_mouseDown = true;
}

void HideAllButton::mouseReleaseEvent(QMouseEvent *e) {
	auto mouseDown = base::take(_mouseDown);
	if (mouseDown && _mouseOver) {
		manager()->clearAll();
	}
}

void HideAllButton::paintEvent(QPaintEvent *e) {
	Painter p(this);

	const auto card = cardRect();
	const auto colors = Ayra::NotifyPalette();
	Ayra::PaintNotifyCard(p, card, st::notifyHideAllRadius);
	const auto over = _overAnimation.value(_mouseOver ? 1. : 0.);
	if (over > 0.) {
		auto hq = PainterHighQualityEnabler(p);
		const auto line = st::lineWidth;
		p.setOpacity(over);
		p.setPen(Qt::NoPen);
		p.setBrush(colors.soft);
		p.drawRoundedRect(
			card.marginsRemoved({ line, line, line, line }),
			st::notifyHideAllRadius - line,
			st::notifyHideAllRadius - line);
		p.setOpacity(1.);
	}
	p.setFont(st::semiboldFont);
	p.setPen(colors.accent);
	p.drawText(card, tr::lng_notification_hide_all(tr::now), style::al_center);
}

} // namespace internal
} // namespace Default
} // namespace Notifications
} // namespace Window
