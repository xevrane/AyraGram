/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/object_ptr.h"
#include "mtproto/sender.h"
#include "ui/effects/animations.h"
#include "ui/text/text_variant.h"
#include "ui/rp_widget.h"

namespace style {
struct RoundButton;
} // namespace style;

namespace Main {
class Account;
} // namespace Main;

namespace Ui {
class RoundButton;
class CrossFadeAnimation;
class FlatLabel;
template <typename Widget>
class FadeWrap;
} // namespace Ui

namespace Intro {
namespace details {

struct Data;
enum class StackAction;
enum class Animate;

enum class StepHeader {
	Logo, // App logo, dropped when the window is too low.
	Reserved, // The step shows its own widget in the logo place.
	None,
};

// Fades button colors on hover instead of switching them at once.
void SetupSmoothHover(not_null<Ui::RoundButton*> button);

// Rounded background for the fields that can't paint it themselves.
class FieldFrame final : public Ui::RpWidget {
public:
	FieldFrame(QWidget *parent, int dividerLeft = 0);

	void setActive(bool active);
	void setError(bool error);

private:
	void paintEvent(QPaintEvent *e) override;

	const int _dividerLeft = 0;
	bool _active = false;
	bool _error = false;
	Ui::Animations::Simple _activeAnimation;
	Ui::Animations::Simple _errorAnimation;

};

class Step : public Ui::RpWidget {
public:
	Step(
		QWidget *parent,
		not_null<Main::Account*> account,
		not_null<Data*> data,
		bool hasCover = false);
	~Step();

	QAccessible::Role accessibilityRole() override {
		return QAccessible::Role::Dialog;
	}
	QString accessibilityName() override {
		return _titleText.current();
	}
	QString accessibilityDescription() override {
		return _descriptionText.current().text;
	}

	[[nodiscard]] Main::Account &account() const {
		return *_account;
	}

	// It should not be called in StartWidget, in other steps it should be
	// present and not changing.
	[[nodiscard]] MTP::Sender &api() const;
	void apiClear();

	virtual void finishInit() {
	}
	virtual void setInnerFocus() {
		setFocus();
	}

	void setGoCallback(
		Fn<void(Step *step, StackAction action, Animate animate)> callback);
	void setStepBelowCallback(Fn<Step*()> callback);
	void setShowResetCallback(Fn<void()> callback);
	void setShowTermsCallback(Fn<void()> callback);
	void setCancelNearestDcCallback(Fn<void()> callback);
	void setAcceptTermsCallback(
		Fn<void(Fn<void()> callback)> callback);

	void prepareShowAnimated(Step *after);
	void showAnimated(Animate animate);
	void showFast();
	[[nodiscard]] bool animating() const;
	void setShowAnimationClipping(QRect clipping);

	[[nodiscard]] bool hasCover() const;
	[[nodiscard]] virtual bool hasBack() const;
	virtual void activate();
	virtual void cancelled();
	virtual void finished();

	virtual void submit() = 0;
	[[nodiscard]] virtual rpl::producer<QString> nextButtonText() const;
	[[nodiscard]] virtual auto nextButtonStyle() const
		-> rpl::producer<const style::RoundButton*>;
	[[nodiscard]] virtual rpl::producer<> nextButtonFocusRequests() const;

	[[nodiscard]] int contentLeft() const;
	[[nodiscard]] int contentTop() const;
	[[nodiscard]] bool logoShown() const;
	[[nodiscard]] QRect cardRect() const;

	void setErrorCentered(bool centered);
	void showError(rpl::producer<QString> text);
	void hideError() {
		showError(rpl::single(QString()));
	}

protected:
	void paintEvent(QPaintEvent *e) override;
	void resizeEvent(QResizeEvent *e) override;

	void setTitleText(rpl::producer<QString> titleText);
	void setDescriptionText(v::text::data &&descriptionText);
	bool paintAnimated(QPainter &p, QRect clip);

	void fillSentCodeData(const MTPDauth_sentCode &type);

	[[nodiscard]] not_null<Data*> getData() const {
		return _data;
	}
	void finish(const MTPauth_Authorization &auth, QImage &&photo = {});
	void finish(const MTPUser &user, QImage &&photo = {});
	void createSession(
		const MTPUser &user,
		QImage photo,
		const QVector<MTPDialogFilter> &filters,
		bool tagsEnabled);

	void goBack();

	template <typename StepType>
	void goNext() {
		goNext(new StepType(parentWidget(), _account, _data));
	}

	template <typename StepType>
	void goNextOrBack() {
		if (dynamic_cast<StepType*>(stepBelow())) {
			goBack();
		} else {
			goNext<StepType>();
		}
	}

	template <typename StepType>
	void goReplace(Animate animate) {
		goReplace(new StepType(parentWidget(), _account, _data), animate);
	}

	void showResetButton() {
		if (_showResetCallback) _showResetCallback();
	}
	void showTerms() {
		if (_showTermsCallback) _showTermsCallback();
	}
	void acceptTerms(Fn<void()> callback) {
		if (_acceptTermsCallback) {
			_acceptTermsCallback(callback);
		}
	}
	void cancelNearestDcRequest() {
		if (_cancelNearestDcCallback) _cancelNearestDcCallback();
	}

	virtual int errorTop() const;
	[[nodiscard]] virtual StepHeader header() const {
		return StepHeader::Logo;
	}
	[[nodiscard]] virtual int contentHeight() const;

private:
	struct CoverAnimation {
		CoverAnimation() = default;
		CoverAnimation(CoverAnimation &&other) = default;
		CoverAnimation &operator=(CoverAnimation &&other) = default;
		~CoverAnimation();

		std::unique_ptr<Ui::CrossFadeAnimation> title;
		std::unique_ptr<Ui::CrossFadeAnimation> description;

		// From content top till the next button top.
		QPixmap contentSnapshotWas;
		QPixmap contentSnapshotNow;

		QRect clipping;
	};
	void updateLabelsPosition();
	[[nodiscard]] int headerHeight() const;
	[[nodiscard]] QRect switchRect() const;
	void paintContentSnapshot(
		QPainter &p,
		const QPixmap &snapshot,
		float64 alpha,
		float64 howMuchHidden);
	void refreshError(const QString &text);

	void goNext(Step *step);
	void goReplace(Step *step, Animate animate);
	[[nodiscard]] Step *stepBelow() const;

	[[nodiscard]] CoverAnimation prepareCoverAnimation(Step *step);
	[[nodiscard]] QPixmap prepareContentSnapshot();
	[[nodiscard]] QPixmap prepareSlideAnimation();
	void showFinished();

	void prepareCoverMask();
	void paintCover(QPainter &p, int top);

	const not_null<Main::Account*> _account;
	const not_null<Data*> _data;
	mutable std::optional<MTP::Sender> _api;

	bool _hasCover = false;
	Fn<void(Step *step, StackAction action, Animate animate)> _goCallback;
	Fn<Step*()> _stepBelowCallback;
	Fn<void()> _showResetCallback;
	Fn<void()> _showTermsCallback;
	Fn<void()> _cancelNearestDcCallback;
	Fn<void(Fn<void()> callback)> _acceptTermsCallback;

	rpl::variable<QString> _titleText;
	object_ptr<Ui::FlatLabel> _title;
	rpl::variable<TextWithEntities> _descriptionText;
	object_ptr<Ui::FadeWrap<Ui::FlatLabel>> _description;

	bool _errorCentered = false;
	rpl::variable<QString> _errorText;
	object_ptr<Ui::FadeWrap<Ui::FlatLabel>> _error = { nullptr };

	Ui::Animations::Simple _a_show;
	CoverAnimation _coverAnimation;
	Ui::Animations::Simple _switchAnimation;
	QPixmap _switchWas;
	QPixmap _switchNow;
	bool _switchBack = false;
	QPixmap _coverMask;

};


} // namespace details
} // namespace Intro
