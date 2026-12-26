// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "ayra/ui/settings/settings_appearance.h"

#include "lang_auto.h"
#include "api/api_news_feed.h"
#include "ayra/ui/boxes/font_selector.h"
#include "ayra/ui/components/avatar_corners_preview.h"
#include "ayra/ui/ayra_icon_picker.h"
#include "ayra/ui/settings/ayra_builder.h"
#include "ayra/ui/settings/ayra_info_switch.h"
#include "ayra/ui/settings/settings_ayra_utils.h"
#include "ayra/ui/settings/settings_main.h"
#include "ayra/ayra_features.h"
#include "ayra/ayra_settings.h"
#include "ayra/ayra_ui_settings.h"
#include "inline_bots/bot_attach_web_view.h"
#include "main/main_app_config.h"
#include "main/main_session.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/padding_wrap.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/painter.h"
#include "window/window_session_controller.h"

#include <QtWidgets/QApplication>

#include "styles/style_ayra_icons.h"
#include "styles/style_ayra_styles.h"
#include "styles/style_dialogs.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_wallet.h"

namespace Settings {

using namespace Builder;
using namespace AyraBuilder;

namespace {

bool HasDrawerBots(not_null<Window::SessionController*> controller) {
	// todo: maybe iterate through all accounts
	const auto bots = &controller->session().attachWebView();
	for (const auto &bot : bots->attachBots()) {
		if (!bot.inMainMenu || !bot.media) {
			continue;
		}
		return true;
	}
	return false;
}

void RepaintAll() {
	for (const auto widget : QApplication::allWidgets()) {
		widget->update();
	}
}

void BuildIconPicker(SectionBuilder &builder) {
	builder.addSubsectionTitle({
		.id = u"ayra/appIcon"_q,
		.title = rpl::single(u"App icon"_q),
		.keywords = { u"logo"_q, u"cat"_q },
	});
	builder.add([](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		return { .widget = object_ptr<Ayra::IconPicker>(ctx.container) };
	});
	builder.addSkip();
}

void BuildLookAndMotion(
		SectionBuilder &builder,
		AyraSectionBuilder &ayra) {
	namespace F = Ayra::Features;
	auto &data = F::Get();
	const auto controller = builder.controller();

	builder.addSubsectionTitle(rpl::single(u"Look and motion"_q));
	ayra.addSlider({
		.id = u"ayra/glow"_q,
		.title = rpl::single(u"Background glow"_q),
		.steps = F::kGlowMax / F::kGlowStep + 1,
		.current = data.glow.current() / F::kGlowStep,
		.onChanged = [](int index) {
			F::Get().glow = index * F::kGlowStep;
			RepaintAll();
		},
		.onFinalChanged = [](int index) {
			F::Get().glow = index * F::kGlowStep;
			F::Save();
			RepaintAll();
		},
		.formatLabel = [](int index) {
			return index
				? (QString::number(index * F::kGlowStep) + '%')
				: u"Off"_q;
		},
		.keywords = { u"purple"_q, u"light"_q },
	});
	ayra.addSlider({
		.id = u"ayra/motion"_q,
		.title = rpl::single(u"Animation speed"_q),
		.steps = F::kMotionCount,
		.current = data.motion.current(),
		.onFinalChanged = [](int index) {
			F::Set(F::Get().motion, index);
		},
		.formatLabel = F::MotionName,
		.keywords = { u"smooth"_q, u"fast"_q, u"slow"_q },
	});
	AddInfoSwitch(builder, {
		.id = u"ayra/compactList"_q,
		.title = u"Compact chat list"_q,
		.about = u"Smaller rows, so you see more chats at once."_q,
		.checked = data.compactList.value(),
		.change = [=](bool value) {
			F::Set(F::Get().compactList, value);
			ShowRestartPrompt(controller);
		},
		.keywords = { u"small"_q, u"rows"_q },
	});
	builder.addSkip();
	builder.addDividerText(rpl::single(
		u"The glow is seen in the dark theme, behind chats without their own"
			" wallpaper."_q));
	builder.addSkip();
}

void BuildAppIcon(SectionBuilder &builder, AyraSectionBuilder &ayra) {
#if defined Q_OS_WIN || defined Q_OS_MAC
	builder.addSkip();
	ayra.addSettingToggle({
		.id = u"ayra/hideNotificationBadge"_q,
		.title = tr::ayra_HideNotificationBadge(),
		.getter = &AyraSettings::hideNotificationBadge,
		.setter = &AyraSettings::setHideNotificationBadge,
	});
	builder.addSkip();
	builder.addDividerText(tr::ayra_HideNotificationBadgeDescription());
	builder.addSkip();
#else // Q_OS_WIN || Q_OS_MAC
	builder.addDivider();
	builder.addSkip();
#endif // Q_OS_WIN || Q_OS_MAC
}

void BuildAvatarCorners(SectionBuilder &builder, AyraSectionBuilder &ayra) {
	const auto settings = &AyraSettings::getInstance();
	const auto controller = builder.controller();

	const auto mapRadius = [](int val) {
		if (val == 0) {
			return tr::ayra_AvatarCornersSquare(tr::now).toUpper();
		} else if (val == AyraUiSettings::kMaxAvatarCorners) {
			return tr::ayra_AvatarCornersCircle(tr::now).toUpper();
		}
		return QString::number(val);
	};

	builder.add([=](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		const auto container = ctx.container;
		auto title = object_ptr<Ui::FlatLabel>(
			container,
			tr::ayra_AvatarCorners(),
			st::defaultSubsectionTitle);
		const auto titleRaw = title.data();

		const auto badge = Ui::CreateChild<Ui::PaddingWrap<Ui::FlatLabel>>(
			container,
			object_ptr<Ui::FlatLabel>(
				container,
				settings->avatarCornersValue() | rpl::map(mapRadius),
				st::settingsPremiumNewBadge),
			st::ayraBetaBadgePadding);
		badge->show();
		badge->setAttribute(Qt::WA_TransparentForMouseEvents);
		badge->paintRequest() | rpl::on_next([=] {
			auto p = QPainter(badge);
			auto hq = PainterHighQualityEnabler(p);
			p.setPen(Qt::NoPen);
			p.setBrush(st::windowBgActive);
			const auto r = st::ayraBetaBadgePadding.left();
			p.drawRoundedRect(badge->rect(), r, r);
		}, badge->lifetime());

		titleRaw->geometryValue() | rpl::on_next([=](QRect geometry) {
			badge->moveToLeft(
				geometry.x()
					+ titleRaw->textMaxWidth()
					+ st::settingsPremiumNewBadgePosition.x(),
				geometry.y()
					+ (geometry.height() - badge->height()) / 2);
		}, badge->lifetime());

		return {
			.widget = std::move(title),
			.margin = st::defaultSubsectionTitlePadding,
		};
	}, [] {
		return SearchEntry{
			.id = u"ayra/avatarCorners"_q,
			.title = tr::ayra_AvatarCorners(tr::now),
		};
	});

	auto previewRaw = static_cast<AvatarCornersPreview*>(nullptr);
	builder.add([&](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		auto preview = object_ptr<AvatarCornersPreview>(
			ctx.container,
			controller);
		previewRaw = preview.data();
		const auto vMargin = st::settingsButtonNoIcon.padding
			- st::defaultDialogRow.padding;
		return {
			.widget = std::move(preview),
			.margin = QMargins(0, vMargin.top(), 0, vMargin.bottom()),
		};
	});

	ayra.addSlider({
		.id = u"ayra/avatarCornersSlider"_q,
		.title = rpl::single(QString()),
		.showTitle = false,
		.steps = AyraUiSettings::kMaxAvatarCorners + 1,
		.current = settings->avatarCorners(),
		.onChanged = [=](int val) {
			AyraSettings::getInstance().setAvatarCorners(val);
			if (previewRaw) {
				previewRaw->update();
			}
		},
		.onFinalChanged = [=](int val) {
			AyraSettings::getInstance().setAvatarCorners(val);
			ShowRestartPrompt(controller);
		},
	});

	ayra.addSettingToggle({
		.id = u"ayra/singleCornerRadius"_q,
		.title = tr::ayra_SingleCornerRadius(),
		.getter = &AyraSettings::singleCornerRadius,
		.setter = &AyraSettings::setSingleCornerRadius,
	});

	builder.addSkip();
	builder.addDividerText(tr::ayra_SingleCornerRadiusDescription());
	builder.addSkip();
}

void BuildAppearance(SectionBuilder &builder, AyraSectionBuilder &ayra) {
	const auto settings = &AyraSettings::getInstance();

	builder.addSubsectionTitle(tr::ayra_CategoryAppearance());

	ayra.addSettingToggle({
		.id = u"ayra/materialSwitches"_q,
		.altIds = { u"ayra/newSwitchStyle"_q },
		.title = tr::ayra_MaterialSwitches(),
		.getter = &AyraSettings::materialSwitches,
		.setter = &AyraSettings::setMaterialSwitches,
	});
	ayra.addSettingToggle({
		.id = u"ayra/disableCustomBackgrounds"_q,
		.altIds = { u"ayra/customThemes"_q },
		.title = tr::ayra_DisableCustomBackgrounds(),
		.getter = &AyraSettings::disableCustomBackgrounds,
		.setter = &AyraSettings::setDisableCustomBackgrounds,
	});
	ayra.addSettingToggle({
		.id = u"ayra/hidePremiumStatuses"_q,
		.title = tr::ayra_HidePremiumStatuses(),
		.getter = &AyraSettings::hidePremiumStatuses,
		.setter = &AyraSettings::setHidePremiumStatuses,
	});

	const auto controller = builder.controller();
	builder.addButton({
		.id = u"ayra/monoFont"_q,
		.title = tr::ayra_MonospaceFont(),
		.st = &st::settingsButtonNoIcon,
		.label = rpl::combine(
			settings->monoFontValue(),
			tr::ayra_FontDefault()
		) | rpl::map([](const QString &font, const QString &fallback) {
			return font.isEmpty() ? fallback : font;
		}),
		.onClick = [=] {
			AyraUi::FontSelectorBox::Show(
				controller,
				[=](const QString &font) {
					AyraSettings::getInstance().setMonoFont(font);
				});
		},
	});

	ayra.addSectionDivider();
}

void BuildChatFolders(SectionBuilder &builder, AyraSectionBuilder &ayra) {
	builder.addSubsectionTitle(tr::ayra_ChatFoldersHeader());

	ayra.addSettingToggle({
		.id = u"ayra/hideNotificationCounters"_q,
		.altIds = { u"ayra/tabCounter"_q },
		.title = tr::ayra_HideNotificationCounters(),
		.getter = &AyraSettings::hideNotificationCounters,
		.setter = &AyraSettings::setHideNotificationCounters,
	});
	ayra.addSettingToggle({
		.id = u"ayra/hideAllChatsFolder"_q,
		.altIds = { u"ayra/hideAllChats"_q },
		.title = tr::ayra_HideAllChats(),
		.getter = &AyraSettings::hideAllChatsFolder,
		.setter = &AyraSettings::setHideAllChatsFolder,
	});

	ayra.addSectionDivider();
}

void BuildTrayElements(SectionBuilder &builder, AyraSectionBuilder &ayra) {
	builder.addSubsectionTitle(tr::ayra_TrayElementsHeader());

	ayra.addSettingToggle({
		.id = u"ayra/showGhostToggleInTray"_q,
		.title = tr::ayra_EnableGhostModeTray(),
		.getter = &AyraSettings::showGhostToggleInTray,
		.setter = &AyraSettings::setShowGhostToggleInTray,
	});

#if defined Q_OS_WIN || defined Q_OS_MAC
	ayra.addSettingToggle({
		.id = u"ayra/showStreamerToggleInTray"_q,
		.title = tr::ayra_EnableStreamerModeTray(),
		.getter = &AyraSettings::showStreamerToggleInTray,
		.setter = &AyraSettings::setShowStreamerToggleInTray,
	});
#endif // Q_OS_WIN || Q_OS_MAC

	ayra.addSectionDivider();
}

void BuildDrawerElements(SectionBuilder &builder, AyraSectionBuilder &ayra) {
	builder.addSubsectionTitle(tr::ayra_DrawerElementsHeader());

	ayra.addSettingToggle({
		.id = u"ayra/showMyProfileInDrawer"_q,
		.title = tr::lng_menu_my_profile(),
		.getter = &AyraSettings::showMyProfileInDrawer,
		.setter = &AyraSettings::setShowMyProfileInDrawer,
		.icon = { &st::menuIconProfile },
	});

	const auto controller = builder.controller();
	if (controller && HasDrawerBots(controller)) {
		ayra.addSettingToggle({
			.id = u"ayra/showBotsInDrawer"_q,
			.title = tr::lng_filters_type_bots(),
			.getter = &AyraSettings::showBotsInDrawer,
			.setter = &AyraSettings::setShowBotsInDrawer,
			.icon = { &st::menuIconBot },
		});
	}

	ayra.addSettingToggle({
		.id = u"ayra/showNewGroupInDrawer"_q,
		.title = tr::lng_create_group_title(),
		.getter = &AyraSettings::showNewGroupInDrawer,
		.setter = &AyraSettings::setShowNewGroupInDrawer,
		.icon = { &st::menuIconGroups },
	});
	ayra.addSettingToggle({
		.id = u"ayra/showNewChannelInDrawer"_q,
		.title = tr::lng_create_channel_title(),
		.getter = &AyraSettings::showNewChannelInDrawer,
		.setter = &AyraSettings::setShowNewChannelInDrawer,
		.icon = { &st::menuIconChannel },
	});
	ayra.addSettingToggle({
		.id = u"ayra/showContactsInDrawer"_q,
		.title = tr::lng_menu_contacts(),
		.getter = &AyraSettings::showContactsInDrawer,
		.setter = &AyraSettings::setShowContactsInDrawer,
		.icon = { &st::menuIconUserShow },
	});
	ayra.addSettingToggle({
		.id = u"ayra/showCallsInDrawer"_q,
		.title = tr::lng_menu_calls(),
		.getter = &AyraSettings::showCallsInDrawer,
		.setter = &AyraSettings::setShowCallsInDrawer,
		.icon = { &st::menuIconPhone },
	});
	ayra.addSettingToggle({
		.id = u"ayra/showSavedMessagesInDrawer"_q,
		.title = tr::lng_saved_messages(),
		.getter = &AyraSettings::showSavedMessagesInDrawer,
		.setter = &AyraSettings::setShowSavedMessagesInDrawer,
		.icon = { &st::menuIconSavedMessages },
	});
	ayra.addSettingToggle({
		.id = u"ayra/showLReadToggleInDrawer"_q,
		.title = tr::ayra_LReadMessages(),
		.getter = &AyraSettings::showLReadToggleInDrawer,
		.setter = &AyraSettings::setShowLReadToggleInDrawer,
		.icon = { &st::ayraLReadMenuIcon },
	});
	ayra.addSettingToggle({
		.id = u"ayra/showSReadToggleInDrawer"_q,
		.title = tr::ayra_SReadMessages(),
		.getter = &AyraSettings::showSReadToggleInDrawer,
		.setter = &AyraSettings::setShowSReadToggleInDrawer,
		.icon = { &st::ayraSReadMenuIcon },
	});
	if (controller && controller->session().appConfig().walletAvailable()) {
		ayra.addSettingToggle({
			.id = u"ayra/showMoneyInDrawer"_q,
			.title = tr::lng_wallet_menu(),
			.getter = &AyraSettings::showMoneyInDrawer,
			.setter = &AyraSettings::setShowMoneyInDrawer,
			.icon = { &st::walletMenuIcon },
		});
	}
	if (controller && Api::NewsAvailable(&controller->session())) {
		ayra.addSettingToggle({
			.id = u"ayra/showNewsInDrawer"_q,
			.title = tr::lng_menu_news(),
			.getter = &AyraSettings::showNewsInDrawer,
			.setter = &AyraSettings::setShowNewsInDrawer,
			.icon = { &st::menuIconNews },
		});
	}
	ayra.addSettingToggle({
		.id = u"ayra/showNightModeToggleInDrawer"_q,
		.title = tr::lng_menu_night_mode(),
		.getter = &AyraSettings::showNightModeToggleInDrawer,
		.setter = &AyraSettings::setShowNightModeToggleInDrawer,
		.icon = { &st::menuIconNightMode },
	});
	ayra.addSettingToggle({
		.id = u"ayra/showGhostToggleInDrawer"_q,
		.title = tr::ayra_GhostModeToggle(),
		.getter = &AyraSettings::showGhostToggleInDrawer,
		.setter = &AyraSettings::setShowGhostToggleInDrawer,
		.icon = { &st::ayraGhostIcon },
	});

#if defined Q_OS_WIN || defined Q_OS_MAC
	ayra.addSettingToggle({
		.id = u"ayra/showStreamerToggleInDrawer"_q,
		.title = tr::ayra_StreamerModeToggle(),
		.getter = &AyraSettings::showStreamerToggleInDrawer,
		.setter = &AyraSettings::setShowStreamerToggleInDrawer,
		.icon = { &st::ayraStreamerModeMenuIcon },
	});
#endif // Q_OS_WIN || Q_OS_MAC

	builder.addSkip();
}

const auto kMeta = BuildHelper({
	.id = AyraAppearance::Id(),
	.parentId = AyraMain::Id(),
	.title = &tr::ayra_CategoryAppearance,
	.icon = &st::menuIconPalette,
}, [](SectionBuilder &builder) {
	auto ayra = AyraSectionBuilder(builder);

	builder.addSkip();
	BuildIconPicker(builder);
	BuildAppIcon(builder, ayra);
	BuildLookAndMotion(builder, ayra);
	BuildAvatarCorners(builder, ayra);
	BuildAppearance(builder, ayra);
	BuildChatFolders(builder, ayra);
	BuildTrayElements(builder, ayra);
	BuildDrawerElements(builder, ayra);
	builder.addSkip();
});

} // namespace

rpl::producer<QString> AyraAppearance::title() {
	return tr::ayra_CategoryAppearance();
}

AyraAppearance::AyraAppearance(
		QWidget *parent,
		not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

void AyraAppearance::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

Type AyraAppearanceId() {
	return AyraAppearance::Id();
}

} // namespace Settings
