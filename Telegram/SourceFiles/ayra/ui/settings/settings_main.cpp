// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "ayra/ui/settings/settings_main.h"

#include "lang_auto.h"
#include "ayra/ayra_features.h"
#include "ayra/ui/ayra_updater.h"
#include "ayra/ui/settings/ayra_info_switch.h"
#include "ayra/ui/settings/settings_about.h"
#include "ayra/ui/settings/settings_appearance.h"
#include "ayra/ui/settings/settings_ayra.h"
#include "ayra/ui/settings/settings_chats.h"
#include "ayra/ui/settings/settings_features.h"
#include "ayra/ui/settings/settings_filters.h"
#include "ayra/ui/settings/settings_general.h"
#include "ayra/ui/settings/settings_other.h"
#include "ayra/ui/ayra_logo.h"
#include "ayra/ayra_settings.h"
#include "core/version.h"
#include "data/data_chat_participant_status.h"
#include "settings/sections/settings_main.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/painter.h"
#include "ui/vertical_list.h"
#include "window/window_session_controller.h"

#include "styles/style_ayra_icons.h"
#include "styles/style_ayra_settings.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"

namespace Settings {

using namespace Builder;

namespace {

void BuildLogo(SectionBuilder &builder) {
	builder.add([](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		auto logo = object_ptr<Ui::RpWidget>(ctx.container);
		const auto logoRaw = logo.data();
		logoRaw->resize(
			st::settingsCloudPasswordIconSize,
			st::settingsCloudPasswordIconSize);
		logoRaw->setNaturalWidth(st::settingsCloudPasswordIconSize);
		logoRaw->paintRequest(
		) | rpl::on_next([=] {
			auto p = QPainter(logoRaw);
			const auto image = AyraAssets::currentAppLogoPad();
			if (!image.isNull()) {
				const auto size = st::settingsCloudPasswordIconSize;
				const auto scaled = image.scaled(
					size * style::DevicePixelRatio(),
					size * style::DevicePixelRatio(),
					Qt::KeepAspectRatio,
					Qt::SmoothTransformation);
				p.drawImage(QRect(0, 0, size, size), scaled);
			}
		}, logoRaw->lifetime());
		return { .widget = std::move(logo), .align = style::al_top };
	});
}

void BuildVersionInfo(SectionBuilder &builder) {
	builder.add([](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		return {
			.widget = object_ptr<Ui::FlatLabel>(
				ctx.container,
				rpl::single(
					u"AyraGram Desktop v"_q
						+ QString::fromLatin1(AppVersionStr)),
				st::boxTitle),
			.align = style::al_top,
		};
	});

	builder.addSkip();

	builder.add([](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		return {
			.widget = object_ptr<Ui::FlatLabel>(
				ctx.container,
				tr::ayra_SettingsDescription(),
				st::centeredBoxLabel),
			.align = style::al_top,
		};
	});
}

void BuildCategories(SectionBuilder &builder) {
	builder.addSkip();
	builder.addSkip();
	builder.addSkip();
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();

	builder.addSubsectionTitle(tr::ayra_CategoriesHeader());

	builder.addSectionButton({
		.title = rpl::single(u"Ghost Mode"_q),
		.targetSection = AyraGhost::Id(),
		.icon = { &st::ayraGhostIcon },
	});
	builder.addSectionButton({
		.title = rpl::single(u"AyraGram Features"_q),
		.targetSection = AyraFeatures::Id(),
		.icon = { &st::menuIconPremium },
	});
	builder.addSectionButton({
		.title = tr::ayra_CategoryFilters(),
		.targetSection = AyraFilters::Id(),
		.icon = { &st::menuIconTagFilter },
	});
	builder.addSectionButton({
		.title = tr::ayra_CategoryGeneral(),
		.targetSection = AyraGeneral::Id(),
		.icon = { &st::menuIconShowAll },
	});
	builder.addSectionButton({
		.title = tr::ayra_CategoryAppearance(),
		.targetSection = AyraAppearance::Id(),
		.icon = { &st::menuIconPalette },
	});
	builder.addSectionButton({
		.title = tr::ayra_CategoryChats(),
		.targetSection = AyraChats::Id(),
		.icon = { &st::menuIconChatBubble },
	});
	builder.addSectionButton({
		.title = tr::ayra_CategoryOther(),
		.targetSection = AyraOther::Id(),
		.icon = { &st::menuIconFave },
	});
	builder.addSectionButton({
		.title = rpl::single(u"About AyraGram"_q),
		.targetSection = AyraAbout::Id(),
		.icon = { &st::menuIconInfo },
	});
}

void BuildUpdates(SectionBuilder &builder) {
	if (!Ayra::Updater::Supported()) {
		return;
	}
	const auto controller = builder.controller();

	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(u"Updates"_q));
	builder.addButton({
		.id = u"ayra/checkUpdates"_q,
		.title = rpl::single(u"Check for updates"_q),
		.st = &st::settingsButtonNoIcon,
		.label = Ayra::Updater::StatusValue(
		) | rpl::map(Ayra::Updater::SettingsText),
		.onClick = [=] { Ayra::Updater::Act(&controller->window()); },
		.keywords = { u"version"_q, u"new"_q, u"download"_q },
	});
	AyraBuilder::AddFeatureSwitch(
		builder,
		u"ayra/autoUpdate"_q,
		u"Check by itself"_q,
		u"A few times a day, while the app is open."_q,
		Ayra::Features::Get().autoUpdate);
	builder.addSkip();
	builder.addDividerText(rpl::single(
		u"Updates come from the AyraGram page on GitHub. GitHub sees your IP"
			" address, but not your Telegram account. Nothing is installed"
			" without your OK."_q));
}

const auto kMeta = BuildHelper({
	.id = AyraMain::Id(),
	.parentId = MainId(),
	.title = &tr::ayra_AyraPreferences,
	.icon = &st::menuIconPremium,
}, [](SectionBuilder &builder) {
	BuildLogo(builder);
	builder.addSkip();
	BuildVersionInfo(builder);
	BuildCategories(builder);
	BuildUpdates(builder);
});

} // namespace

rpl::producer<QString> AyraMain::title() {
	return rpl::single(QString());
}

AyraMain::AyraMain(
		QWidget *parent,
		not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

void AyraMain::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

Type AyraMainId() {
	return AyraMain::Id();
}

} // namespace Settings
