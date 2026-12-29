// AyraGram: parts of the side menu and of the two-sided Settings.
#include "ayra/ui/ayra_panels.h"

#include "ayra/ayra_features.h"
#include "ayra/ui/ayra_empty_chat.h"
#include "ayra/ui/ayra_tint.h"
#include "data/data_peer.h"
#include "data/data_user.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "settings/settings_common_session.h"
#include "settings/settings_search.h"
#include "settings/sections/settings_main.h"
#include "ui/painter.h"
#include "ui/ui_utility.h"
#include "ui/widgets/box_content_divider.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/menu/menu_add_action_callback.h"
#include "ui/widgets/menu/menu_add_action_callback_factory.h"
#include "ui/widgets/popup_menu.h"
#include "ui/widgets/scroll_area.h"
#include "window/window_session_controller.h"
#include "mainwindow.h"
#include "styles/style_chat.h" // popupMenuExpandedSeparator
#include "styles/style_dialogs.h"
#include "styles/style_info.h"
#include "styles/style_layers.h"

#include <QtGui/QCursor>
#include <QtGui/QPainterPath>

#include <cmath>

namespace Ayra {
namespace {

constexpr auto kGlide = crl::time(220);
constexpr auto kFade = crl::time(160);
constexpr auto kFlight = crl::time(440);
constexpr auto kPi = 3.14159265358979323846;

constexpr auto kSidebarWidth = 324;
constexpr auto kSidebarHeader = 56;
constexpr auto kSettingsWidth = 940;
constexpr auto kSettingsHeight = 720;
constexpr auto kPageMinimal = 392;
constexpr auto kRowRadius = 10; // The same as in SettingsButton.
constexpr auto kRowInset = 6;
constexpr auto kRowGap = 2; // Between the highlights of two rows.
constexpr auto kRescan = crl::time(300);
constexpr auto kCardRadius = 14;
constexpr auto kCardsSkip = 14;

bool BuildingNow/* = false*/;
bool FlightPending/* = false*/;
QPointer<SettingsSidebar> LastSidebar;

[[nodiscard]] int S(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] bool Dark() {
	return st::windowBg->c.lightness() < 128;
}

[[nodiscard]] qulonglong RowId(const Settings::Type &type) {
	return qulonglong(reinterpret_cast<quintptr>(type.get()));
}

[[nodiscard]] std::vector<Ui::RpWidget*> Dividers(
		not_null<QWidget*> inside) {
	auto result = std::vector<Ui::RpWidget*>();
	for (const auto child : inside->findChildren<QWidget*>()) {
		if (const auto one = dynamic_cast<Ui::BoxContentDivider*>(child)) {
			result.push_back(one);
		} else if (child->property("ayra-divider").toBool()) {
			if (const auto one = dynamic_cast<Ui::RpWidget*>(child)) {
				result.push_back(one);
			}
		}
	}
	return result;
}

// Some lists and pictures paint their own square background, so the corners
// of the cards are finished on top of everything.
class CardCorners final : public Ui::RpWidget {
public:
	explicit CardCorners(not_null<QWidget*> parent) : RpWidget(parent) {
		setAttribute(Qt::WA_TransparentForMouseEvents);
		show();
	}

	void setRanges(std::vector<std::pair<int, int>> ranges) {
		if (_ranges != ranges) {
			_ranges = std::move(ranges);
			update();
		}
	}

protected:
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(st::boxDividerBg);
		const auto clip = e->rect();
		const auto radius = S(kCardRadius);
		auto from = 0;
		for (const auto &[top, bottom] : _ranges) {
			if (top - from > S(8)) {
				paintCorners(p, clip, from, top, radius);
			}
			from = std::max(from, bottom);
		}
	}

private:
	void paintCorners(
			QPainter &p,
			QRect clip,
			int from,
			int till,
			int radius) const {
		const auto right = width() - radius;
		const auto low = till - radius;
		const auto parts = {
			QRect(0, from, radius, radius),
			QRect(right, from, radius, radius),
			QRect(0, low, radius, radius),
			QRect(right, low, radius, radius),
		};
		auto card = QPainterPath();
		for (const auto &part : parts) {
			if (!part.intersects(clip)) {
				continue;
			} else if (card.isEmpty()) {
				card.addRoundedRect(
					QRectF(0, from, width(), till - from),
					radius,
					radius);
			}
			auto square = QPainterPath();
			square.addRect(part);
			p.drawPath(square.subtracted(card));
		}
	}

	std::vector<std::pair<int, int>> _ranges;

};

class Cards final : public Ui::RpWidget {
public:
	explicit Cards(not_null<Ui::RpWidget*> inner)
	: RpWidget(inner)
	, _inner(inner)
	, _corners(Ui::CreateChild<CardCorners>(inner.get())) {
		setAttribute(Qt::WA_TransparentForMouseEvents);
		_inner->sizeValue() | rpl::on_next([=](QSize size) {
			setGeometry(QRect(QPoint(), size));
			lower();
			_corners->setGeometry(QRect(QPoint(), size));
			_corners->raise();
			_scanned = 0;
			update();
		}, lifetime());
		lower();
		show();
	}

protected:
	void paintEvent(QPaintEvent *e) override {
		const auto now = crl::now();
		if (!_scanned || now - _scanned >= kRescan) {
			_scanned = now;
			scan();
		}

		auto p = QPainter(this);
		auto hq = PainterHighQualityEnabler(p);
		const auto clip = e->rect();
		auto from = 0;
		for (const auto &[top, bottom] : _ranges) {
			if (from <= clip.y() + clip.height() && top >= clip.y()) {
				paintCard(p, from, top);
			}
			from = std::max(from, bottom);
		}
	}

private:
	void scan() {
		// The card is already behind the rows, keep its round corners.
		for (const auto child : _inner->findChildren<QWidget*>()) {
			if (!child->property("ayra-card").toBool()
				&& dynamic_cast<Ui::SettingsButton*>(child)) {
				child->setProperty("ayra-card", true);
				child->update();
			}
		}
		auto ranges = std::vector<std::pair<int, int>>();
		for (const auto divider : Dividers(_inner)) {
			if (!divider->property("ayra-flat").toBool()) {
				divider->setProperty("ayra-flat", true);
				divider->update();
				rpl::merge(
					divider->geometryValue() | rpl::to_empty,
					divider->shownValue() | rpl::to_empty
				) | rpl::on_next([=] {
					_scanned = 0;
					crl::on_main(this, [=] { update(); });
				}, lifetime());
			}
			if (divider->isVisibleTo(_inner) && divider->height() > 0) {
				// Only the part that its parents really show.
				auto visible = divider->rect().marginsRemoved({
					0,
					divider->property("ayra-top").toInt(),
					0,
					divider->property("ayra-bottom").toInt(),
				});
				auto widget = (QWidget*)divider;
				while (widget != _inner.get()) {
					visible.translate(widget->pos());
					widget = widget->parentWidget();
					visible = visible.intersected(widget->rect());
				}
				if (!visible.isEmpty()) {
					ranges.emplace_back(
						visible.y(),
						visible.y() + visible.height());
				}
			}
		}
		ranges::sort(ranges);
		ranges.emplace_back(height(), height());
		_ranges = std::move(ranges);
		// Not while painting.
		crl::on_main(this, [=, ranges = _ranges] {
			if (_inner->children().back() != _corners.get()) {
				_corners->raise();
			}
			_corners->setRanges(ranges);
		});
	}

	void paintCard(QPainter &p, int from, int till) const {
		if (till - from <= S(8)) {
			return;
		}
		const auto radius = float64(S(kCardRadius));
		const auto rect = QRectF(0, from, width(), till - from);
		p.setPen(Qt::NoPen);
		p.setBrush(st::windowBg);
		p.drawRoundedRect(rect, radius, radius);

		// A thin light edge on top.
		const auto line = float64(st::lineWidth);
		p.save();
		p.setClipRect(QRectF(0, from, width(), radius));
		auto light = QLinearGradient(0, from, 0, from + radius);
		light.setColorAt(0., QColor(255, 255, 255, Dark() ? 24 : 0));
		light.setColorAt(1., QColor(255, 255, 255, 0));
		p.setPen(QPen(QBrush(light), line));
		p.setBrush(Qt::NoBrush);
		p.drawRoundedRect(
			rect.marginsRemoved(
				{ line / 2., line / 2., line / 2., line / 2. }),
			radius,
			radius);
		p.restore();
	}

	const not_null<Ui::RpWidget*> _inner;
	const not_null<CardCorners*> _corners;
	std::vector<std::pair<int, int>> _ranges;
	crl::time _scanned = 0;

};

class Flight final : public Ui::RpWidget {
public:
	Flight(
		QWidget *parent,
		QPixmap photo,
		QRect from,
		QRect to,
		Fn<void()> done)
	: RpWidget(parent)
	, _photo(std::move(photo))
	, _from(from)
	, _to(to)
	, _done(std::move(done)) {
		setAttribute(Qt::WA_TransparentForMouseEvents);
		setGeometry(_from.united(_to).marginsAdded({ 2, 2, 2, 2 }));
		show();
		raise();
		_progress.start([=] {
			update();
			if (!_progress.animating()) {
				_done();
				crl::on_main(this, [=] { delete this; });
			}
		}, 0., 1., kFlight, anim::easeOutCubic);
	}

protected:
	void paintEvent(QPaintEvent *e) override {
		const auto progress = _progress.value(1.);
		const auto mix = [&](int a, int b) {
			return a + (b - a) * progress;
		};
		const auto rect = QRectF(
			mix(_from.x(), _to.x()),
			mix(_from.y(), _to.y()),
			mix(_from.width(), _to.width()),
			mix(_from.height(), _to.height())).translated(-pos());
		auto p = QPainter(this);
		auto hq = PainterHighQualityEnabler(p);
		p.drawPixmap(rect, _photo, QRectF(_photo.rect()));
	}

private:
	const QPixmap _photo;
	const QRect _from;
	const QRect _to;
	const Fn<void()> _done;
	Ui::Animations::Simple _progress;

};

class SearchPill final : public Ui::AbstractButton {
public:
	using AbstractButton::AbstractButton;

protected:
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		auto hq = PainterHighQualityEnabler(p);
		const auto line = float64(st::lineWidth);
		p.setPen(QPen(
			isOver() ? st::windowBgActive->c : st::filterInputBorderFg->c,
			line));
		p.setBrush(st::filterInputInactiveBg);
		p.drawRoundedRect(
			QRectF(rect()).marginsRemoved(
				{ line / 2., line / 2., line / 2., line / 2. }),
			S(kRowRadius),
			S(kRowRadius));
		p.setFont(st::normalFont);
		p.setPen(st::windowSubTextFg);
		p.drawText(
			rect().marginsRemoved({ S(14), 0, S(14), 0 }),
			tr::lng_dlg_filter(tr::now),
			style::al_left);
	}
	void onStateChanged(State was, StateChangeSource source) override {
		update();
	}

};

} // namespace

void PhotoGlow::paint(
		QPainter &p,
		not_null<PeerData*> peer,
		QPoint center,
		int size) {
	const auto key = peer->userpicUniqueKey(_view);
	const auto ratio = style::DevicePixelRatio();
	const auto full = size * ratio;
	if (_image.width() != full || _key != key) {
		_key = key;
		const auto small = PeerData::GenerateUserpicImage(
			peer,
			_view,
			S(48) * ratio,
			0).scaled(
				5,
				5,
				Qt::IgnoreAspectRatio,
				Qt::SmoothTransformation);
		_image = small.scaled(
			full,
			full,
			Qt::IgnoreAspectRatio,
			Qt::SmoothTransformation
		).convertToFormat(QImage::Format_ARGB32_Premultiplied);
		auto q = QPainter(&_image);
		const auto half = full / 2.;
		auto fade = QRadialGradient(half, half, half);
		for (auto i = 0; i <= 8; ++i) {
			const auto part = i / 8.;
			const auto left = (1. + std::cos(part * kPi)) / 2.;
			fade.setColorAt(part, QColor(0, 0, 0, int(255 * left * left)));
		}
		q.setCompositionMode(QPainter::CompositionMode_DestinationIn);
		q.fillRect(_image.rect(), fade);
		q.end();
		_image.setDevicePixelRatio(ratio);
	}
	const auto was = p.opacity();
	p.setOpacity(std::min(
		was * (Dark() ? .5 : .4) * Features::Glow(),
		1.));
	p.drawImage(center - QPoint(size / 2, size / 2), _image);
	p.setOpacity(was);
}

RowGlide::RowGlide(not_null<Ui::RpWidget*> container)
: RpWidget(container)
, _container(container) {
	setAttribute(Qt::WA_TransparentForMouseEvents);
	_container->sizeValue() | rpl::on_next([=](QSize size) {
		setGeometry(QRect(QPoint(), size));
		if (!_scanQueued) {
			_scanQueued = true;
			crl::on_main(this, [=] {
				_scanQueued = false;
				scan();
			});
		}
	}, lifetime());
	scan();
	show();
}

void RowGlide::scan() {
	for (const auto child : _container->findChildren<QWidget*>()) {
		const auto row = dynamic_cast<Ui::SettingsButton*>(child);
		if (!row || row->property("ayra-glide").toBool()) {
			continue;
		}
		row->setProperty("ayra-glide", true);
		row->events() | rpl::on_next([=](not_null<QEvent*> e) {
			if (e->type() == QEvent::Enter) {
				showMark(_hover, row);
			} else if (e->type() == QEvent::Leave
				|| e->type() == QEvent::Hide) {
				if (_hover.row == row) {
					hideMark(_hover);
				}
			}
		}, lifetime());
	}
	raise();
	update();
}

void RowGlide::setActive(QWidget *row) {
	if (!row) {
		hideMark(_active);
	} else if (_active.row != row || !_active.shown) {
		showMark(_active, row);
	}
}

void RowGlide::showMark(Mark &mark, QWidget *row) {
	const auto visible = mark.opacity.value(mark.shown ? 1. : 0.);
	const auto from = current(mark);
	const auto glide = (visible > .15) && !from.isEmpty();
	mark.row = row;
	mark.from = glide ? from : target(mark);
	mark.move.stop();
	if (glide) {
		mark.move.start(
			[=, &mark] { updateMark(mark); },
			0.,
			1.,
			kGlide,
			anim::easeOutCubic);
	}
	mark.shown = true;
	mark.opacity.start([=, &mark] { updateMark(mark); }, visible, 1., kFade);
	updateMark(mark);
}

void RowGlide::hideMark(Mark &mark) {
	if (mark.shown) {
		mark.shown = false;
		mark.opacity.start([=, &mark] { updateMark(mark); }, 1., 0., kFade);
	}
}

// Only the place where the highlight was and where it is now.
void RowGlide::updateMark(Mark &mark) {
	const auto now = current(mark).toAlignedRect().marginsAdded(
		{ 1, 1, 1, 1 });
	update(mark.painted.united(now));
}

QRectF RowGlide::target(const Mark &mark) const {
	if (!mark.row || !_container->isAncestorOf(mark.row.data())) {
		return QRectF();
	}
	const auto position = mark.row->mapTo(_container.get(), QPoint());
	return QRectF(QRect(position, mark.row->size()).marginsRemoved(
		{ S(kRowInset), S(kRowGap), S(kRowInset), S(kRowGap) }));
}

QRectF RowGlide::current(const Mark &mark) const {
	const auto to = target(mark);
	const auto progress = mark.move.value(1.);
	if (progress >= 1. || to.isEmpty()) {
		return to;
	}
	const auto mix = [&](float64 a, float64 b) {
		return a + (b - a) * progress;
	};
	return QRectF(
		mix(mark.from.x(), to.x()),
		mix(mark.from.y(), to.y()),
		mix(mark.from.width(), to.width()),
		mix(mark.from.height(), to.height()));
}

void RowGlide::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);
	p.setPen(Qt::NoPen);
	const auto paint = [&](Mark &mark, QColor color) {
		const auto opacity = mark.opacity.value(mark.shown ? 1. : 0.);
		const auto rect = current(mark);
		mark.painted = rect.toAlignedRect().marginsAdded({ 1, 1, 1, 1 });
		if (opacity > 0. && !rect.isEmpty()) {
			p.setOpacity(opacity);
			p.setBrush(color);
			p.drawRoundedRect(rect, S(kRowRadius), S(kRowRadius));
		}
	};
	auto active = st::windowActiveTextFg->c;
	active.setAlpha(Dark() ? 44 : 36);
	paint(_active, active);
	paint(_hover, Dark() ? Themed(QColor(200, 185, 255, 36)) : QColor(70, 40, 160, 24));
}

PeekCat::PeekCat(QWidget *parent, rpl::producer<bool> hiding)
: RpWidget(parent)
, _lookTimer([=] { look(); })
, _blinkTimer([=] {
	if (!anim::Disabled()) {
		_blinking.start([=] { update(); }, 0., 1., crl::time(170));
	}
})
, _winkTimer([=] {
	_winked = false;
	_winking.start([=] { update(); }, 1., 0., kFade);
}) {
	resize(S(100), S(66));
	setCursor(style::cur_pointer);
	std::move(hiding) | rpl::on_next([=](bool now) {
		if (_hiding != now) {
			_hiding = now;
			_hidingShown.start(
				[=] { update(); },
				now ? 0. : 1.,
				now ? 1. : 0.,
				crl::time(260));
		}
	}, lifetime());
	_lookTimer.callEach(crl::time(33));
	_blinkTimer.callEach(crl::time(3300));
	show();
}

void PeekCat::look() {
	if (!isVisible() || _hiding) {
		return;
	}
	const auto delta = QPointF(mapFromGlobal(QCursor::pos()) - rect().center());
	const auto length = std::hypot(delta.x(), delta.y());
	const auto power = std::min(length / S(160), 1.);
	const auto to = (length > 0.)
		? QPointF(
			delta.x() / length * power * 6.,
			delta.y() / length * power * 4.)
		: QPointF();
	const auto now = _eyes + (to - _eyes) * .35;
	if ((now - _eyes).manhattanLength() > .02) {
		_eyes = now;
		update();
	}
}

void PeekCat::mousePressEvent(QMouseEvent *e) {
	if (e->button() != Qt::LeftButton) {
		return;
	}
	_hopping.start([=] { update(); }, 0., 1., crl::time(520));
	if (!_winked) {
		_winked = true;
		_winking.start([=] { update(); }, 0., 1., kFade);
	}
	_winkTimer.callOnce(crl::time(900));
}

void PeekCat::enterEventHook(QEnterEvent *e) {
	_over = true;
	_rising.start([=] { update(); }, 0., 1., kGlide, anim::easeOutBack);
}

void PeekCat::leaveEventHook(QEvent *e) {
	_over = false;
	_rising.start([=] { update(); }, 1., 0., kGlide, anim::easeOutCubic);
}

void PeekCat::paintEvent(QPaintEvent *e) {
	const auto hiding = _hidingShown.value(_hiding ? 1. : 0.);
	const auto wink = _winking.value(_winked ? 1. : 0.);
	const auto blinked = _blinking.animating()
		? std::sin(_blinking.value(1.) * kPi)
		: 0.;
	const auto hopped = _hopping.animating() ? _hopping.value(1.) : 1.;
	const auto jump = std::abs(std::sin(hopped * 2 * kPi)) * (1. - hopped);
	const auto rise = _rising.value(_over ? 1. : 0.);

	auto p = QPainter(this);
	auto hq = PainterHighQualityEnabler(p);
	const auto opacity = 1. - .5 * hiding;
	p.setOpacity(opacity);
	p.scale(width() / 100., width() / 100.);
	p.translate(
		_eyes.x() * .2,
		12. - rise * 9. - jump * 12. + hiding * 5.);
	p.setPen(Qt::NoPen);
	p.setBrush(st::windowActiveTextFg);
	p.drawPath(CatHead());

	p.translate(_eyes.x() * .7, _eyes.y() * .7);
	const auto color = st::mainMenuBg->c;
	const auto eye = [&](float64 left, float64 shown) {
		if (shown > 0.) {
			const auto height = std::max(16. * (1. - .9 * blinked), 1.6);
			const auto radius = std::min(3.5, height / 2.);
			p.setOpacity(opacity * shown);
			p.setPen(Qt::NoPen);
			p.setBrush(color);
			p.drawRoundedRect(
				QRectF(left, 48. - height / 2., 7., height),
				radius,
				radius);
		}
	};
	const auto arc = [&](
			QPointF from,
			QPointF middle,
			float64 width,
			float64 shown) {
		if (shown > 0.) {
			auto path = QPainterPath(from);
			path.quadTo(from + middle, from + QPointF(width, 0));
			p.setOpacity(opacity * shown);
			p.setBrush(Qt::NoBrush);
			p.setPen(QPen(color, 5.5, Qt::SolidLine, Qt::RoundCap));
			p.drawPath(path);
		}
	};
	eye(33., 1. - hiding);
	eye(60., (1. - hiding) * (1. - wink));
	arc({ 56., 50. }, { 7.5, -8. }, 15., wink * (1. - hiding));
	arc({ 30., 48. }, { 6.5, 6. }, 13., hiding);
	arc({ 57., 48. }, { 6.5, 6. }, 13., hiding);
}

void SetupCards(not_null<Ui::RpWidget*> inner) {
	Ui::CreateChild<Cards>(inner.get());
}

int CardsSkip() {
	return S(kCardsSkip);
}

void TagRow(QWidget *row, const Settings::Type &type) {
	if (row) {
		row->setProperty("ayra-row", RowId(type));
	}
}

SettingsSidebar::SettingsSidebar(
	QWidget *parent,
	not_null<Window::SessionController*> controller,
	Fn<void(Settings::Type)> open)
: RpWidget(parent)
, _controller(controller)
, _open(std::move(open))
, _search(object_ptr<SearchPill>(this))
, _menuToggle(this, st::infoLayerTopBarMenu)
, _scroll(this) {
	LastSidebar = this;

	_search->setAccessibleName(tr::lng_dlg_filter(tr::now));
	_search->setClickedCallback([=] {
		_open(Settings::Search::Id());
	});
	_menuToggle->setClickedCallback([=] { showMenu(); });

	BuildingNow = true;
	const auto guard = gsl::finally([] { BuildingNow = false; });
	auto section = Settings::MainId()->create(
		_scroll.data(),
		controller,
		_scroll.data(),
		rpl::single(Settings::Container::Layer));
	_section = _scroll->setOwnedWidget(std::move(section)).get();
	_section->sectionShowOther() | rpl::on_next(_open, _section->lifetime());
	for (const auto divider : Dividers(_section)) {
		divider->setProperty("ayra-line", true);
	}
	// The window behind is round at the bottom, keep it visible.
	for (const auto child : _section->findChildren<QWidget*>()) {
		if (dynamic_cast<Ui::SettingsButton*>(child)) {
			child->setProperty("ayra-card", true);
		}
	}
	_glide = Ui::CreateChild<RowGlide>(
		static_cast<Ui::RpWidget*>(_section));
	_section->show();
}

SettingsSidebar::~SettingsSidebar() = default;

int SettingsSidebar::Width() {
	return S(kSidebarWidth);
}

int SettingsSidebar::MinimalParentWidth() {
	return Width() + S(kPageMinimal) + 2 * S(24);
}

QSize SettingsSidebar::LayerSize(QSize parent) {
	return QSize(
		std::min(S(kSettingsWidth), parent.width() - 2 * S(24)),
		std::min(S(kSettingsHeight), parent.height() - 2 * S(20)));
}

bool SettingsSidebar::Building() {
	return BuildingNow;
}

void SettingsSidebar::setActive(const std::vector<Settings::Type> &types) {
	for (const auto &type : types) {
		for (const auto child : _section->findChildren<QWidget*>()) {
			if (child->property("ayra-row").toULongLong() == RowId(type)) {
				_glide->setActive(child);
				return;
			}
		}
	}
	_glide->setActive(nullptr);
}

void SettingsSidebar::showFinished() {
	_section->showFinished();
}

void SettingsSidebar::setPhoto(not_null<Ui::RpWidget*> photo) {
	_photo = photo.get();
	if (FlightPending) {
		photo->hide();
	}
}

void SettingsSidebar::showMenu() {
	_menu = base::make_unique_q<Ui::PopupMenu>(
		this,
		st::popupMenuExpandedSeparator);
	_section->fillTopBarMenu(Ui::Menu::CreateAddActionCallback(_menu));
	if (_menu->empty()) {
		_menu = nullptr;
		return;
	}
	_menu->popup(_menuToggle->mapToGlobal(
		QPoint(0, _menuToggle->height() - S(8))));
}

void SettingsSidebar::resizeEvent(QResizeEvent *e) {
	const auto header = S(kSidebarHeader);
	const auto height = S(36);
	const auto left = S(12);
	const auto toggle = _menuToggle->width();
	_menuToggle->moveToRight(S(4), (header - _menuToggle->height()) / 2);
	_search->setGeometry(
		left,
		(header - height) / 2,
		width() - left - toggle - S(8),
		height);
	const auto inner = width() - st::lineWidth;
	_scroll->setGeometry(0, header, inner, this->height() - header);
	_section->resizeToWidth(inner);
}

void SettingsSidebar::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto line = st::windowFg->c;
	line.setAlpha(18);
	p.fillRect(width() - st::lineWidth, 0, st::lineWidth, height(), line);
}

void OpenSettingsWithFlight(
		not_null<Window::SessionController*> controller,
		not_null<Ui::RpWidget*> photo) {
	const auto body = controller->widget()->body();
	const auto global = [&](not_null<QWidget*> widget) {
		return QRect(
			body->mapFromGlobal(widget->mapToGlobal(QPoint())),
			widget->size());
	};
	if (anim::Disabled()) {
		controller->showSettings();
		return;
	}
	const auto from = global(photo);
	auto image = Ui::GrabWidget(photo);

	// The side menu is destroyed here together with its photo.
	FlightPending = true;
	LastSidebar = nullptr;
	controller->showSettings();
	FlightPending = false;

	const auto to = LastSidebar ? LastSidebar->_photo : nullptr;
	if (to) {
		Ui::CreateChild<Flight>(
			body.get(),
			std::move(image),
			from,
			global(to.data()),
			[=] { if (to) to->show(); });
	}
}

} // namespace Ayra
