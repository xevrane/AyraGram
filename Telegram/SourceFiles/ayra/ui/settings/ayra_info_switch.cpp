// This file is part of AyraGram Desktop.
#include "ayra/ui/settings/ayra_info_switch.h"

#include "ayra/ayra_features.h"
#include "lang/lang_keys.h"
#include "settings/settings_common.h"
#include "ui/boxes/time_picker_box.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/slide_wrap.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_ayra_settings.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_settings.h"
#include "styles/style_widgets.h"

namespace Settings::AyraBuilder {
namespace {

constexpr auto kTimeStep = 15;

[[nodiscard]] int S(int value) {
	return style::ConvertScale(value);
}

class LockButton final : public Ui::AbstractButton {
public:
	explicit LockButton(QWidget *parent) : AbstractButton(parent) {
		resize(S(32), S(32));
	}

	void setLocked(bool locked) {
		_locked = locked;
		setAccessibleName(locked ? u"Unlock"_q : u"Lock"_q);
		update();
	}
	[[nodiscard]] bool locked() const {
		return _locked;
	}

private:
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		auto hq = PainterHighQualityEnabler(p);
		if (isOver()) {
			p.setPen(Qt::NoPen);
			p.setBrush(st::windowBgRipple);
			p.drawEllipse(rect());
		}
		const auto color = _locked
			? st::windowActiveTextFg->c
			: st::windowSubTextFg->c;
		p.setOpacity((_locked || isOver()) ? 1. : .55);
		p.scale(width() / 32., height() / 32.);
		p.setPen(QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap));
		p.setBrush(Qt::NoBrush);
		auto shackle = QPainterPath(QPointF(12.5, 15.));
		shackle.lineTo(12.5, 12.);
		shackle.arcTo(QRectF(12.5, 8.5, 7., 7.), 180., -180.);
		shackle.lineTo(19.5, _locked ? 15. : 12.5);
		p.drawPath(shackle);
		p.setPen(Qt::NoPen);
		p.setBrush(color);
		p.drawRoundedRect(QRectF(10., 15., 12., 8.5), 2.2, 2.2);
	}
	void onStateChanged(State was, StateChangeSource source) override {
		update();
	}

	bool _locked = false;

};

class InfoSwitch final : public Ui::RippleButton {
public:
	InfoSwitch(QWidget *parent, InfoSwitchArgs &&args)
	: RippleButton(parent, st::defaultRippleAnimation)
	, _name(args.title)
	, _title(Ui::CreateChild<Ui::FlatLabel>(this, args.title, st::boxLabel))
	, _about(Ui::CreateChild<Ui::FlatLabel>(
		this,
		args.about,
		st::ayraInfoSwitchAbout)) {
		if (args.radio) {
			_view = std::make_unique<Ui::RadioView>(
				st::defaultRadio,
				false,
				[=] { update(); });
		} else {
			_view = std::make_unique<Ui::ToggleView>(
				st::settingsButtonNoIcon.toggle,
				false,
				[=] { update(); });
		}
		_radio = args.radio;
		for (const auto label : { _title, _about }) {
			label->setAttribute(Qt::WA_TransparentForMouseEvents);
		}
		setAccessibleName(_name);

		std::move(args.checked) | rpl::on_next([=](bool checked) {
			_view->setChecked(checked, _ready
				? anim::type::normal
				: anim::type::instant);
		}, lifetime());
		_ready = true;

		const auto change = args.change;
		setClickedCallback([=] {
			if (_lock && _lock->locked()) {
				return;
			}
			change(_radio || !_view->checked());
		});
		if (const auto lock = args.lock) {
			_lock = Ui::CreateChild<LockButton>(this);
			std::move(args.locked) | rpl::on_next([=](bool locked) {
				_lock->setLocked(locked);
				update();
			}, lifetime());
			_lock->setClickedCallback([=] { lock(!_lock->locked()); });
		}
	}

private:
	[[nodiscard]] int side() const {
		return st::settingsButtonNoIcon.padding.left();
	}
	int resizeGetHeight(int width) override {
		const auto size = _view->getSize();
		const auto left = side() + (_radio ? (size.width() + S(16)) : 0);
		const auto right = side()
			+ (_radio ? 0 : (size.width() + S(16)))
			+ (_lock ? (_lock->width() + S(6)) : 0);
		const auto available = std::max(width - left - right, S(60));
		_title->resizeToWidth(available);
		_about->resizeToWidth(available);
		_title->moveToLeft(left, S(9), width);
		_about->moveToLeft(
			left,
			_title->y() + _title->height() + S(2),
			width);
		const auto height = _about->y() + _about->height() + S(9);
		if (_lock) {
			_lock->moveToLeft(
				width - side() - size.width() - S(12) - _lock->width(),
				(height - _lock->height()) / 2,
				width);
		}
		return height;
	}
	void paintEvent(QPaintEvent *e) override {
		auto p = Painter(this);
		if (isOver() || isDown()) {
			p.fillRect(e->rect(), st::windowBgOver);
		}
		paintRipple(p, 0, 0);
		const auto size = _view->getSize();
		p.setOpacity((_lock && _lock->locked()) ? .4 : 1.);
		_view->paint(
			p,
			_radio ? side() : (width() - side() - size.width()),
			_radio ? (S(9) + S(1)) : ((height() - size.height()) / 2),
			width());
	}
	void onStateChanged(State was, StateChangeSource source) override {
		RippleButton::onStateChanged(was, source);
		update();
	}

	const QString _name;
	const not_null<Ui::FlatLabel*> _title;
	const not_null<Ui::FlatLabel*> _about;
	std::unique_ptr<Ui::AbstractCheckView> _view;
	LockButton *_lock = nullptr;
	bool _radio = false;
	bool _ready = false;

};

void ShowTimeBox(
		not_null<Window::SessionController*> controller,
		const QString &title,
		int now,
		Fn<void(int)> done) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		auto values = std::vector<TimeId>();
		auto phrases = std::vector<QString>();
		for (auto i = 0; i != Ayra::Features::kDayMinutes; i += kTimeStep) {
			values.push_back(i);
			phrases.push_back(Ayra::Features::MinutesText(i));
		}
		box->setTitle(rpl::single(title));
		const auto take = Ui::TimePickerBox(
			box,
			std::move(values),
			std::move(phrases),
			now / kTimeStep * kTimeStep);
		box->addButton(tr::lng_settings_save(), [=] {
			const auto result = int(take());
			box->closeBox();
			done(result);
		});
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}

} // namespace

not_null<Ui::RpWidget*> AddInfoSwitch(
		not_null<Ui::VerticalLayout*> container,
		InfoSwitchArgs &&args) {
	return container->add(
		object_ptr<InfoSwitch>(container, std::move(args)));
}

void AddInfoSwitch(
		Builder::SectionBuilder &builder,
		InfoSwitchArgs &&args) {
	builder.add([&](const Builder::BuildContext &ctx) {
		const auto id = args.id;
		v::match(ctx, [&](const Builder::WidgetContext &wctx) {
			const auto row = AddInfoSwitch(wctx.container, std::move(args));
			if (wctx.highlights && !id.isEmpty()) {
				wctx.highlights->push_back(
					std::make_pair(id, HighlightEntry{ row.get(), {} }));
			}
		}, [&](const Builder::SearchContext &sctx) {
			if (!id.isEmpty()) {
				sctx.entries->push_back({
					.id = id,
					.title = args.title,
					.keywords = args.keywords,
					.section = sctx.sectionId,
				});
			}
		});
	});
}

void AddFeatureSwitch(
		Builder::SectionBuilder &builder,
		const QString &id,
		const QString &title,
		const QString &about,
		rpl::variable<bool> &field,
		QStringList keywords) {
	const auto raw = &field;
	AddInfoSwitch(builder, {
		.id = id,
		.title = title,
		.about = about,
		.checked = field.value(),
		.change = [=](bool value) { Ayra::Features::Set(*raw, value); },
		.keywords = std::move(keywords),
	});
}

void AddHours(
		not_null<Ui::VerticalLayout*> container,
		not_null<Window::SessionController*> controller,
		rpl::producer<bool> shown,
		Fn<int()> from,
		Fn<int()> till,
		Fn<void(int from, int till)> change) {
	const auto wrap = container->add(
		object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
			container,
			object_ptr<Ui::VerticalLayout>(container)));
	const auto inner = wrap->entity();
	const auto changes = inner->lifetime().make_state<rpl::event_stream<>>();
	const auto add = [&](const QString &title, bool first) {
		const auto now = [=] { return first ? from() : till(); };
		AddButtonWithLabel(
			inner,
			rpl::single(title),
			changes->events_starting_with({}) | rpl::map([=] {
				return Ayra::Features::MinutesText(now());
			}),
			st::settingsButtonNoIcon
		)->setClickedCallback([=] {
			ShowTimeBox(
				controller,
				title,
				now(),
				crl::guard(inner, [=](int minutes) {
					const auto other = first ? till() : from();
					if (minutes == other) {
						controller->showToast(
							u"Choose two different times."_q);
						return;
					}
					change(first ? minutes : other, first ? other : minutes);
					changes->fire({});
				}));
		});
	};
	add(u"From"_q, true);
	add(u"Until"_q, false);
	wrap->toggleOn(std::move(shown), anim::type::normal);
	wrap->finishAnimating();
}

} // namespace Settings::AyraBuilder
