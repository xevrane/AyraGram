// AyraGram: parts of the side menu and of the two-sided Settings.
#pragma once

#include "base/object_ptr.h"
#include "base/timer.h"
#include "base/unique_qptr.h"
#include "settings/settings_type.h"
#include "ui/effects/animations.h"
#include "ui/rp_widget.h"
#include "ui/userpic_view.h"

namespace Settings {
class AbstractSection;
} // namespace Settings

namespace Ui {
class AbstractButton;
class IconButton;
class PopupMenu;
class ScrollArea;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace Ayra {

// Soft light behind a photo, made from the photo itself.
class PhotoGlow final {
public:
	void paint(QPainter &p, not_null<PeerData*> peer, QPoint center, int size);

private:
	Ui::PeerUserpicView _view;
	InMemoryKey _key;
	QImage _image;

};

// One highlight that glides between the rows of a list.
class RowGlide final : public Ui::RpWidget {
public:
	explicit RowGlide(not_null<Ui::RpWidget*> container);

	void setActive(QWidget *row);

protected:
	void paintEvent(QPaintEvent *e) override;

private:
	struct Mark {
		QPointer<QWidget> row;
		QRectF from;
		QRect painted;
		bool shown = false;
		Ui::Animations::Simple move;
		Ui::Animations::Simple opacity;
	};

	void scan();
	void showMark(Mark &mark, QWidget *row);
	void hideMark(Mark &mark);
	void updateMark(Mark &mark);
	[[nodiscard]] QRectF target(const Mark &mark) const;
	[[nodiscard]] QRectF current(const Mark &mark) const;

	const not_null<Ui::RpWidget*> _container;
	Mark _hover;
	Mark _active;
	bool _scanQueued = false;

};

// The cat that looks out from the bottom of the side menu.
class PeekCat final : public Ui::RpWidget {
public:
	PeekCat(QWidget *parent, rpl::producer<bool> hiding);

protected:
	void paintEvent(QPaintEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void enterEventHook(QEnterEvent *e) override;
	void leaveEventHook(QEvent *e) override;

private:
	void look();

	base::Timer _lookTimer;
	base::Timer _blinkTimer;
	base::Timer _winkTimer;
	Ui::Animations::Simple _blinking;
	Ui::Animations::Simple _winking;
	Ui::Animations::Simple _hopping;
	Ui::Animations::Simple _rising;
	Ui::Animations::Simple _hidingShown;
	QPointF _eyes;
	bool _winked = false;
	bool _over = false;
	bool _hiding = false;

};

// Rounded cards behind the content of a Settings page.
void SetupCards(not_null<Ui::RpWidget*> inner);
[[nodiscard]] int CardsSkip();

// Rows of the left side know which page they open.
void TagRow(QWidget *row, const Settings::Type &type);

class SettingsSidebar final : public Ui::RpWidget {
public:
	SettingsSidebar(
		QWidget *parent,
		not_null<Window::SessionController*> controller,
		Fn<void(Settings::Type)> open);
	~SettingsSidebar();

	[[nodiscard]] static int Width();
	[[nodiscard]] static int MinimalParentWidth();
	[[nodiscard]] static QSize LayerSize(QSize parent);

	// True while the main Settings page is created for the left side.
	[[nodiscard]] static bool Building();

	void setActive(const std::vector<Settings::Type> &types);
	void showFinished();
	void setPhoto(not_null<Ui::RpWidget*> photo);

protected:
	void paintEvent(QPaintEvent *e) override;
	void resizeEvent(QResizeEvent *e) override;

private:
	friend void OpenSettingsWithFlight(
		not_null<Window::SessionController*> controller,
		not_null<Ui::RpWidget*> photo);

	void showMenu();

	const not_null<Window::SessionController*> _controller;
	const Fn<void(Settings::Type)> _open;
	object_ptr<Ui::AbstractButton> _search;
	object_ptr<Ui::IconButton> _menuToggle;
	object_ptr<Ui::ScrollArea> _scroll;
	Settings::AbstractSection *_section = nullptr;
	RowGlide *_glide = nullptr;
	QPointer<Ui::RpWidget> _photo;
	base::unique_qptr<Ui::PopupMenu> _menu;

};

// Opens Settings, the photo flies there from the side menu.
void OpenSettingsWithFlight(
	not_null<Window::SessionController*> controller,
	not_null<Ui::RpWidget*> photo);

} // namespace Ayra
