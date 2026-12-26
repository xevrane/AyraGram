/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/binary_guard.h"
#include "base/object_ptr.h"
#include "base/timer.h"
#include "ui/effects/animations.h"
#include "ui/text/text.h"
#include "ui/rp_widget.h"
#include "ui/userpic_view.h"
#include "window/notifications_manager.h"

#include <QtCore/QTimer>

namespace Ui {
class AbstractButton;
class InputField;
} // namespace Ui

namespace Data {
class DocumentMedia;
class PhotoMedia;
} // namespace Data

namespace Window {
namespace Notifications {
namespace Default {
namespace internal {
class Widget;
class Notification;
class HideAllButton;
} // namespace internal

class Manager;
std::unique_ptr<Manager> Create(System *system);

class Manager final : public Notifications::Manager {
public:
	Manager(System *system);
	~Manager();

	[[nodiscard]] ManagerType type() const override {
		return ManagerType::Default;
	}

	template <typename Method>
	void enumerateNotifications(Method method) {
		for (const auto &notification : _notifications) {
			method(notification);
		}
	}

private:
	friend class internal::Notification;
	friend class internal::HideAllButton;
	friend class internal::Widget;
	using Notification = internal::Notification;
	using HideAllButton = internal::HideAllButton;
	struct SessionSubscription {
		rpl::lifetime subscription;
		rpl::lifetime lifetime;
	};

	[[nodiscard]] QPixmap hiddenUserpicPlaceholder() const;

	void doUpdateAll() override;
	void doShowNotification(NotificationFields &&fields) override;
	void doClearAll() override;
	void doClearAllFast() override;
	void doClearFromTopic(not_null<Data::ForumTopic*> topic) override;
	void doClearFromSublist(not_null<Data::SavedSublist*> sublist) override;
	void doClearFromHistory(not_null<History*> history) override;
	void doClearFromSession(not_null<Main::Session*> session) override;
	void doClearFromItem(not_null<HistoryItem*> item) override;
	bool doSkipToast() const override;
	void doMaybePlaySound(Fn<void()> playSound) override;
	void doMaybeFlashBounce(Fn<void()> flashBounce) override;

	void showNextFromQueue();
	void unlinkFromShown(Notification *remove);
	void startAllHiding();
	void stopAllHiding();
	void checkLastInput();

	void removeWidget(internal::Widget *remove);

	float64 demoMasterOpacity() const;
	void demoMasterOpacityCallback();

	void moveWidgets();
	void changeNotificationHeight(Notification *widget, int newHeight);
	void settingsChanged(ChangeType change);

	bool hasReplyingNotification() const;

	void subscribeToSession(not_null<Main::Session*> session);

	std::vector<std::unique_ptr<Notification>> _notifications;
	base::flat_map<
		not_null<Main::Session*>,
		SessionSubscription> _subscriptions;

	std::unique_ptr<HideAllButton> _hideAll;

	bool _hideAllNeeded = false;
	bool _positionsOutdated = false;
	base::Timer _inputCheckTimer;

	struct QueuedNotification {
		QueuedNotification(NotificationFields &&fields);

		not_null<History*> history;
		MsgId topicRootId = 0;
		PeerId monoforumPeerId = 0;
		not_null<PeerData*> peer;
		Data::ReactionId reaction;
		QString author;
		HistoryItem *item = nullptr;
		int forwardedCount = 0;
		bool fromScheduled = false;
	};
	std::deque<QueuedNotification> _queuedNotifications;

	Ui::Animations::Simple _demoMasterOpacity;
	bool _demoIsShown = false;

	mutable QPixmap _hiddenUserpicPlaceholder;

	rpl::lifetime _lifetime;

};

namespace internal {

class Widget : public Ui::RpWidget {
public:
	enum class Direction {
		Up,
		Down,
	};
	Widget(
		not_null<Manager*> manager,
		QPoint startPosition,
		int shift,
		Direction shiftDirection);

	bool isFadingIn() const {
		return _a_opacity.animating() && !_hiding;
	}

	void updateOpacity();
	void changeShift(int top);
	int currentShift() const {
		return _shift.current();
	}
	void updatePosition(QPoint startPosition, Direction shiftDirection);
	void addToShift(int add);

	// The window is larger than the card: it has space for the shadow
	// and for the row of buttons, so it is never resized in animations.
	[[nodiscard]] QRect cardRect() const;
	[[nodiscard]] int cardHeight() const {
		return _cardHeight;
	}
	void setCardHeight(int height);

protected:
	void hideSlow();
	void hideFast();
	void hideStop();
	void setCardSize(int width, int height, int reserve);

	virtual void cardUpdated() {
	}
	virtual void cardPlaceChanged() {
	}

	[[nodiscard]] Direction direction() const {
		return _direction;
	}
	[[nodiscard]] not_null<Manager*> manager() const {
		return _manager;
	}

private:
	void opacityAnimationCallback();
	void moveByShift();
	void hideAnimated(float64 duration, const anim::transition &func);
	bool shiftAnimationCallback(crl::time now);
	void slideTo(float64 away);
	[[nodiscard]] QPoint computePosition() const;

	const not_null<Manager*> _manager;

	bool _hiding = false;
	base::binary_guard _hidingDelayed;
	Ui::Animations::Simple _a_opacity;

	QPoint _startPosition;
	Direction _direction;
	anim::value _shift;
	Ui::Animations::Basic _shiftAnimation;
	Ui::Animations::Simple _slide;
	float64 _slideAway = 1.;
	int _cardHeight = 0;

};

class Notification final : public Widget {
public:
	Notification(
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
		Direction shiftDirection);

	void startHiding();
	void stopHiding();

	void updateNotifyDisplay();
	void updatePeerPhoto();

	bool isUnlinked() const {
		return !_history;
	}
	bool isReplying() const {
		return _replyArea && !isUnlinked();
	}
	[[nodiscard]] History *maybeHistory() const {
		return _history;
	}

	// Called only by Manager.
	bool unlinkItem(HistoryItem *del);
	bool unlinkHistory(
		History *history = nullptr,
		MsgId topicRootId = 0,
		PeerId monoforumPeerId = 0);
	bool unlinkSession(not_null<Main::Session*> session);
	bool checkLastInput(
		bool hasReplyingNotifications,
		std::optional<crl::time> lastInputTime);

protected:
	void enterEventHook(QEnterEvent *e) override;
	void leaveEventHook(QEvent *e) override;
	void paintEvent(QPaintEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	bool eventFilter(QObject *o, QEvent *e) override;

private:
	void cardUpdated() override;
	void cardPlaceChanged() override;

	bool canReply() const;
	bool canMarkAsRead() const;
	void replyCancel();
	void markAsRead();

	void unlinkHistoryInManager();
	void createButtons();
	void setHovered(bool hovered);
	void showReplyField();
	void sendReply();
	void refreshExpanded(anim::type animated = anim::type::normal);
	void expandCallback();
	void updateChildren();
	[[nodiscard]] int replyBoxHeight() const;
	[[nodiscard]] int expandedTarget() const;
	[[nodiscard]] int expandedMax() const;
	[[nodiscard]] QRect rowRect(int height) const;
	[[nodiscard]] float64 actionsOpacity() const;
	[[nodiscard]] float64 closeOpacity() const;

	void prepareThumbnail(bool allowed);
	[[nodiscard]] QImage thumbnailImage();
	void paintThumbnail(Painter &p, int left);
	void repaintText();
	void paintTitle(Painter &p);
	void paintText(Painter &p);
	void customEmojiCallback();

	[[nodiscard]] Notifications::Manager::NotificationId myId() const;

	const not_null<PeerData*> _peer;

	QImage _cache;
	Ui::Text::String _titleCache;
	Ui::Text::String _textCache;
	QRect _titleRect;
	QRect _textRect;

	QString _time;

	bool _hideReplyButton = false;
	bool _hideMarkAsRead = false;
	bool _hovered = false;
	bool _textsRepaintScheduled = false;
	Ui::Animations::Simple _hoverAnimation;
	Ui::Animations::Simple _expandAnimation;
	int _baseHeight = 0;
	int _expandTo = 0;

	crl::time _started;

	History *_history = nullptr;
	Data::ForumTopic *_topic = nullptr;
	MsgId _topicRootId = 0;
	Data::SavedSublist *_sublist = nullptr;
	PeerId _monoforumPeerId = 0;
	Ui::PeerUserpicView _userpicView;
	QString _author;
	Data::ReactionId _reaction;
	HistoryItem *_item = nullptr;
	int _forwardedCount = 0;
	bool _fromScheduled = false;
	object_ptr<Ui::AbstractButton> _close = { nullptr };
	object_ptr<Ui::AbstractButton> _reply = { nullptr };
	object_ptr<Ui::AbstractButton> _markRead = { nullptr };
	object_ptr<Ui::InputField> _replyArea = { nullptr };
	object_ptr<Ui::AbstractButton> _replySend = { nullptr };
	bool _waitingForInput = true;

	QTimer _hideTimer;

	bool _userpicLoaded = false;

	std::shared_ptr<Data::PhotoMedia> _thumbPhoto;
	std::shared_ptr<Data::DocumentMedia> _thumbDocument;
	bool _hasThumbnail = false;
	bool _thumbnailLoaded = false;

};

class HideAllButton : public Widget {
public:
	HideAllButton(
		not_null<Manager*> manager,
		QPoint startPosition,
		int shift,
		Direction shiftDirection);

	void startHiding();
	void startHidingFast();
	void stopHiding();

protected:
	void enterEventHook(QEnterEvent *e) override;
	void leaveEventHook(QEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void paintEvent(QPaintEvent *e) override;

private:
	void cardPlaceChanged() override;

	Ui::Animations::Simple _overAnimation;
	bool _mouseOver = false;
	bool _mouseDown = false;

};

} // namespace internal
} // namespace Default
} // namespace Notifications
} // namespace Window
