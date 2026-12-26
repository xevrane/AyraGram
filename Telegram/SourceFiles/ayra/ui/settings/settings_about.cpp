// This file is part of AyraGram Desktop.
#include "ayra/ui/settings/settings_about.h"

#include "ayra/ui/ayra_logo.h"
#include "ayra/ui/settings/ayra_info_switch.h"
#include "ayra/ui/settings/settings_main.h"
#include "boxes/keys_legend.h"
#include "core/version.h"
#include "settings/sections/settings_shortcuts.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "ui/painter.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"

#include "styles/style_ayra_settings.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"

namespace Settings {

using namespace Builder;
using namespace AyraBuilder;

namespace {

void AddText(
		SectionBuilder &builder,
		const QString &text,
		const style::FlatLabel &st,
		style::align align,
		QMargins margin = {}) {
	builder.add([&](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		return {
			.widget = object_ptr<Ui::FlatLabel>(ctx.container, text, st),
			.margin = margin,
			.align = align,
		};
	});
}

void BuildNews(SectionBuilder &builder) {
	builder.addSubsectionTitle(rpl::single(u"What's new"_q));
	const auto &padding = st::settingsButtonNoIcon.padding;
	const auto add = [&](const QString &title, const QString &text) {
		const auto skip = style::ConvertScale(4);
		AddText(
			builder,
			title,
			st::defaultPeerListAbout,
			style::al_left,
			{ padding.left(), skip, padding.right(), 0 });
		AddText(
			builder,
			text,
			st::boxLabel,
			style::al_left,
			{ padding.left(), 0, padding.right(), 2 * skip });
	};
	add(
		u"Ghost mode"_q,
		u"Three easy modes, a rule for every chat, a ghost button in chats, a"
			" timer, a warning before you reply and a list of chats you read"
			" secretly."_q);
	add(
		u"Your choice"_q,
		u"Turn every AyraGram feature on or off, pick an app icon, change the"
			" glow and the speed of animations, or make the chat list"
			" smaller."_q);
	add(
		u"Useful"_q,
		u"Quiet hours without notifications, and a backup of your"
			" settings."_q);
}


const auto kMeta = BuildHelper({
	.id = AyraAbout::Id(),
	.parentId = AyraMain::Id(),
	.title = u"About AyraGram"_q,
	.icon = &st::menuIconInfo,
}, [](SectionBuilder &builder) {
	const auto controller = builder.controller();

	builder.addSkip();
	AddText(
		builder,
		u"AyraGram Desktop v"_q + QString::fromLatin1(AppVersionStr),
		st::boxTitle,
		style::al_top);
	builder.addSkip();
	AddText(
		builder,
		u"A clean, modern Telegram app for your desktop."_q,
		st::centeredBoxLabel,
		style::al_top);
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	BuildNews(builder);
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addButton({
		.id = u"ayra/aboutKeys"_q,
		.title = rpl::single(u"All keyboard shortcuts"_q),
		.icon = { &st::menuIconShortcut },
		.onClick = [=] { ShowKeysLegend(&controller->window()); },
	});
	builder.addSectionButton({
		.title = rpl::single(u"Change shortcuts"_q),
		.targetSection = ShortcutsId(),
		.icon = { &st::menuIconEdit },
	});
	builder.addSkip();
	builder.addDividerText(rpl::single(
		u"AyraGram is free and open. It uses the Telegram network, but it is"
			" not made by Telegram. License: GNU GPL version 3."_q));
});

} // namespace

rpl::producer<QString> AyraAbout::title() {
	return rpl::single(u"About AyraGram"_q);
}

AyraAbout::AyraAbout(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

void AyraAbout::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

} // namespace Settings
