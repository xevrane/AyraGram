// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "ayra/ui/settings/settings_other.h"

#include "lang_auto.h"
#include "ayra/ui/settings/ayra_builder.h"
#include "ayra/ui/settings/settings_ayra_utils.h"
#include "ayra/ui/settings/settings_main.h"
#include "ayra/ayra_settings.h"
#include "boxes/abstract_box.h"
#include "core/application.h"
#include "lang/lang_text_entity.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "ui/boxes/confirm_box.h"
#include "ui/text/text_utilities.h"
#include "ui/widgets/buttons.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/integration.h"
#include "ui/painter.h"
#include "ui/rect.h"
#include "ui/vertical_list.h"
#include "window/themes/window_theme.h"
#include "window/window_session_controller.h"

#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"

namespace Settings {

using namespace Builder;
using namespace AyraBuilder;

namespace {

void BuildReduceNetworkActivity(
		SectionBuilder &builder,
		AyraSectionBuilder &ayra) {
	ayra.addSettingToggle({
		.id = u"ayra/reduceNetworkActivity"_q,
		.title = tr::ayra_ReduceNetworkActivity(),
		.getter = &AyraSettings::reduceNetworkActivity,
		.setter = &AyraSettings::setReduceNetworkActivity,
		.icon = { &st::menuIconNetwork },
	});
	builder.addSkip();
	builder.add([](const BuildContext &ctx) {
		v::match(ctx, [&](const WidgetContext &wctx) {
			AddDividerText(
				wctx.container,
				tr::ayra_ReduceNetworkActivityDescription(
					lt_translator,
					tr::ayra_ReduceNetworkActivityTranslator(tr::url(
						u"tg://ayrasettings?s=translationProvider"_q)),
					tr::marked));
		}, [](const SearchContext &) {
		});
	});
}

void BuildOtherThings(SectionBuilder &builder) {
	const auto controller = builder.controller();

	builder.addSkip();
	builder.addButton({
		.id = u"ayra/registerUrlScheme"_q,
		.title = tr::ayra_RegisterURLScheme(),
		.icon = { &st::menuIconLink },
		.onClick = [=] {
			Core::Application::RegisterUrlScheme();
			controller->showToast(tr::lng_box_done(tr::now));
		},
	});
	builder.addButton({
		.id = u"ayra/resetSettings"_q,
		.title = tr::ayra_ResetSettings(),
		.icon = { &st::menuIconRestore },
		.onClick = [=] {
			controller->show(Ui::MakeConfirmBox({
				.text = tr::ayra_ResetSettingsConfirmation(tr::rich),
				.confirmed = [=](Fn<void()> &&close) {
					AyraSettings::reset();
					controller->showToast(tr::lng_box_done(tr::now));
					close();
				},
				.confirmText = tr::lng_box_yes(),
			}));
		},
	});
	builder.addSkip();
}

const auto kMeta = BuildHelper({
	.id = AyraOther::Id(),
	.parentId = AyraMain::Id(),
	.title = &tr::ayra_CategoryOther,
	.icon = &st::menuIconFave,
}, [](SectionBuilder &builder) {
	auto ayra = AyraSectionBuilder(builder);

	builder.addSkip();
	builder.addSubsectionTitle(tr::ayra_CategoryOther());
	BuildReduceNetworkActivity(builder, ayra);
	BuildOtherThings(builder);
});

} // namespace

rpl::producer<QString> AyraOther::title() {
	return tr::ayra_CategoryOther();
}

AyraOther::AyraOther(
		QWidget *parent,
		not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

void AyraOther::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

Type AyraOtherId() {
	return AyraOther::Id();
}

} // namespace Settings
