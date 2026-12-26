// This file is part of AyraGram Desktop.
#include "ayra/ui/settings/settings_features.h"

#include "lang_auto.h"
#include "ayra/ayra_features.h"
#include "ayra/ayra_settings.h"
#include "ayra/ui/ayra_chat_lock.h"
#include "ayra/ui/settings/ayra_builder.h"
#include "ayra/ui/settings/ayra_info_switch.h"
#include "ayra/ui/settings/settings_main.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"

#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"

namespace Settings {

using namespace Builder;
using namespace AyraBuilder;

namespace {

void BuildSpyEssentials(SectionBuilder &builder, AyraSectionBuilder &ayra) {
	builder.addSubsectionTitle(rpl::single(u"Message history"_q));

	ayra.addSettingToggle({
		.id = u"ayra/saveDeletedMessages"_q,
		.title = tr::ayra_SaveDeletedMessages(),
		.getter = &AyraSettings::saveDeletedMessages,
		.setter = &AyraSettings::setSaveDeletedMessages,
	});
	ayra.addSettingToggle({
		.id = u"ayra/saveMessagesHistory"_q,
		.title = tr::ayra_SaveMessagesHistory(),
		.getter = &AyraSettings::saveMessagesHistory,
		.setter = &AyraSettings::setSaveMessagesHistory,
	});

	ayra.addSectionDivider();

	ayra.addSettingToggle({
		.id = u"ayra/saveForBots"_q,
		.title = tr::ayra_MessageSavingSaveForBots(),
		.getter = &AyraSettings::saveForBots,
		.setter = &AyraSettings::setSaveForBots,
	});
}

void BuildOther(SectionBuilder &builder, AyraSectionBuilder &ayra) {
	builder.addSubsectionTitle(tr::ayra_MessageSavingOtherHeader());

	ayra.addSettingToggle({
		.id = u"ayra/localPremium"_q,
		.title = tr::ayra_LocalPremium(),
		.getter = &AyraSettings::localPremium,
		.setter = &AyraSettings::setLocalPremium,
	});
	ayra.addSettingToggle({
		.id = u"ayra/disableAds"_q,
		.title = tr::ayra_DisableAds(),
		.getter = &AyraSettings::disableAds,
		.setter = &AyraSettings::setDisableAds,
	});
}

void BuildSwitches(SectionBuilder &builder) {
	auto &data = Ayra::Features::Get();
	builder.addSubsectionTitle(rpl::single(u"Turn on what you use"_q));
	AddFeatureSwitch(
		builder,
		u"ayra/featureQuickJump"_q,
		u"Quick jump"_q,
		u"Press Ctrl + Space to find any chat, message or setting."_q,
		data.quickJump);
	AddFeatureSwitch(
		builder,
		u"ayra/featureCatchUp"_q,
		u"Catch me up"_q,
		u"A bar above a chat with many new messages. It shows the important"
			" ones first."_q,
		data.catchUp);
	AddFeatureSwitch(
		builder,
		u"ayra/featureWaiting"_q,
		u"Waiting for you"_q,
		u"A list of people who wrote to you and got no answer yet."_q,
		data.waiting);
	AddFeatureSwitch(
		builder,
		u"ayra/featureSnooze"_q,
		u"Snooze"_q,
		u"Hide a chat and get it back later. Chats that are snoozed now still"
			" come back in time."_q,
		data.snooze);
	AddFeatureSwitch(
		builder,
		u"ayra/featureMessageButtons"_q,
		u"Buttons beside messages"_q,
		u"A heart, Reply and Forward next to the message under your"
			" mouse."_q,
		data.messageButtons);
	AddFeatureSwitch(
		builder,
		u"ayra/featureSlideAnswer"_q,
		u"Slide to answer"_q,
		u"Slide the round button to answer a call. Without it you get two big"
			" buttons."_q,
		data.slideAnswer);
	AddFeatureSwitch(
		builder,
		u"ayra/featureCat"_q,
		u"The cat"_q,
		u"It lives on the empty screen, in the side menu and in calls."_q,
		data.cat);
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
}

void BuildChatLock(SectionBuilder &builder) {
	const auto controller = builder.controller();
	builder.addSubsectionTitle(rpl::single(u"Privacy"_q));
	builder.addButton({
		.id = u"ayra/chatLock"_q,
		.title = rpl::single(u"Chat Lock"_q),
		.st = &st::settingsButtonNoIcon,
		.label = Ayra::ChatLock::SettingsLabel(),
		.onClick = [=] { Ayra::ChatLock::ShowSettings(controller); },
		.keywords = { u"pin"_q, u"lock"_q, u"hide"_q },
	});
	builder.addSkip();
	builder.addDividerText(rpl::single(
		u"Locks the chats you choose with a PIN. Here you can set the PIN,"
			" change it or turn it off."_q));
	builder.addSkip();
}

void BuildQuietHours(SectionBuilder &builder) {
	auto &data = Ayra::Features::Get();
	builder.addSubsectionTitle(rpl::single(u"Quiet hours"_q));
	AddFeatureSwitch(
		builder,
		u"ayra/quietHours"_q,
		u"No notifications at these hours"_q,
		u"No sounds and no pop-ups. New messages are still there when you"
			" open the app."_q,
		data.quietHours,
		{ u"night"_q, u"sleep"_q, u"silent"_q, u"sound"_q });
	builder.add([&](const BuildContext &ctx) {
		v::match(ctx, [&](const WidgetContext &wctx) {
			AddHours(
				wctx.container,
				wctx.controller,
				data.quietHours.value(),
				[] { return Ayra::Features::Get().quietFrom.current(); },
				[] { return Ayra::Features::Get().quietTill.current(); },
				[](int from, int till) {
					Ayra::Features::Set(
						Ayra::Features::Get().quietFrom,
						from);
					Ayra::Features::Set(
						Ayra::Features::Get().quietTill,
						till);
				});
		}, [](const SearchContext &) {
		});
	});
	builder.addSkip();
	builder.addDividerText(rpl::single(u"Calls still ring."_q));
	builder.addSkip();
}


const auto kMeta = BuildHelper({
	.id = AyraFeatures::Id(),
	.parentId = AyraMain::Id(),
	.title = u"AyraGram Features"_q,
	.icon = &st::menuIconPremium,
}, [](SectionBuilder &builder) {
	auto ayra = AyraSectionBuilder(builder);

	builder.addSkip();
	BuildSwitches(builder);
	BuildQuietHours(builder);
	BuildChatLock(builder);
	BuildSpyEssentials(builder, ayra);
	ayra.addSectionDivider();
	BuildOther(builder, ayra);
	builder.addSkip();
});

} // namespace

rpl::producer<QString> AyraFeatures::title() {
	return rpl::single(u"AyraGram Features"_q);
}

AyraFeatures::AyraFeatures(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

void AyraFeatures::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

} // namespace Settings
