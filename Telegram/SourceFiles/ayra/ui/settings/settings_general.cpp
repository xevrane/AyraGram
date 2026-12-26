// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "ayra/ui/settings/settings_general.h"

#include "lang_auto.h"
#include "ayra/ui/settings/ayra_builder.h"
#include "ayra/ui/settings/settings_ayra_utils.h"
#include "ayra/ui/settings/settings_main.h"
#include "ayra/ayra_settings.h"
#include "base/platform/base_platform_info.h"
#include "core/application.h"
#include "lang/lang_text_entity.h"
#include "platform/platform_translate_provider.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "ui/boxes/single_choice_box.h"
#include "ui/toast/toast.h"
#include "ui/widgets/buttons.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"

#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"

namespace Settings {

using namespace Builder;
using namespace AyraBuilder;

namespace {

constexpr auto kNativeTranslateAboutDuration = 6 * crl::time(1000);

void BuildTranslator(SectionBuilder &builder, AyraSectionBuilder &ayra) {
	builder.addSubsectionTitle(tr::lng_context_translate());

	const auto settings = &AyraSettings::getInstance();

	const auto options = std::vector{
		std::pair(TranslationProvider::Telegram, u"Telegram"_q),
		std::pair(TranslationProvider::Google, u"Google"_q),
		std::pair(TranslationProvider::Yandex, u"Yandex"_q),
		std::pair(TranslationProvider::Microsoft, u"Microsoft"_q),
	};
	const auto nativeAvailable = Platform::IsTranslateProviderAvailable();
	auto availableOptions = options;
	if (nativeAvailable) {
		availableOptions.push_back(std::pair(
			TranslationProvider::Native,
			[] {
				if constexpr (Platform::IsMac()) {
					return u"macOS"_q;
				} else if constexpr (Platform::IsWindows()) {
					return u"Windows"_q;
				} else {
					return u"Linux"_q;
				}
			}()));
	}
	auto optionLabels = std::vector<QString>();
	optionLabels.reserve(availableOptions.size());
	for (const auto &option : availableOptions) {
		optionLabels.push_back(option.second);
	}

	const auto getIndex = [=](TranslationProvider val) {
		const auto i = ranges::find(
			availableOptions,
			val,
			&std::pair<TranslationProvider, QString>::first);
		return (i != end(availableOptions))
			? int(i - begin(availableOptions))
			: 0;
	};

	auto currentVal = AyraSettings::getInstance().translationProviderValue()
		| rpl::map(getIndex)
		| rpl::map([=](int val) { return availableOptions[val].second; });

	const auto controller = builder.controller();
	const auto button = builder.addButton({
		.id = u"ayra/translationProvider"_q,
		.title = tr::ayra_TranslationProvider(),
		.st = &st::settingsButtonNoIcon,
		.label = std::move(currentVal),
		.onClick = [=] {
			controller->show(Box([=](not_null<Ui::GenericBox*> box) {
				const auto save = [=](int index) {
					const auto option = availableOptions[index].first;
					AyraSettings::getInstance().setTranslationProvider(option);

					if constexpr (Platform::IsMac()) {
						if (option == TranslationProvider::Native) {
							controller->showToast(Ui::Toast::Config{
								.text = tr::lng_translate_settings_use_platform_mac_about(
									tr::now,
									tr::rich),
								.duration = kNativeTranslateAboutDuration,
							});
						}
					}
				};
				SingleChoiceBox(box, {
					.title = tr::ayra_TranslationProvider(),
					.options = optionLabels,
					.initialSelection = getIndex(
						settings->translationProvider()),
					.callback = save,
				});
			}));
		},
	});
	if (button) {
		ayra.addBetaBadge(button);
	}
}

void BuildShowPeerId(SectionBuilder &builder) {
	const auto settings = &AyraSettings::getInstance();

	const auto options = std::vector{
		tr::ayra_SettingsShowID_Hide(tr::now),
		u"Telegram API"_q,
		u"Bot API"_q,
	};

	auto currentVal = AyraSettings::getInstance().showPeerIdValue()
		| rpl::map([=](PeerIdDisplay val) {
			return OptionAt(options, static_cast<int>(val));
		});

	const auto controller = builder.controller();
	builder.addButton({
		.id = u"ayra/showPeerId"_q,
		.altIds = { u"ayra/showIdAndDc"_q },
		.title = tr::ayra_SettingsShowID(),
		.st = &st::settingsButtonNoIcon,
		.label = std::move(currentVal),
		.onClick = [=] {
			controller->show(Box(
				[=](not_null<Ui::GenericBox*> box) {
					const auto save = [=](int index) {
						AyraSettings::getInstance().setShowPeerId(
							static_cast<PeerIdDisplay>(index));
					};
					SingleChoiceBox(box, {
						.title = tr::ayra_SettingsShowID(),
						.options = options,
						.initialSelection = static_cast<int>(settings->showPeerId()),
						.callback = save,
					});
				}));
		},
	});
}

void BuildQoLToggles(SectionBuilder &builder, AyraSectionBuilder &ayra) {
	const auto settings = &AyraSettings::getInstance();

	BuildTranslator(builder, ayra);
	ayra.addSectionDivider();

	builder.addSubsectionTitle(tr::ayra_CategoryGeneral());

	const auto controller = builder.controller();
	ayra.addToggle({
		.id = u"ayra/disableStories"_q,
		.altIds = { u"ayra/hideStories"_q },
		.title = tr::ayra_DisableStories(),
		.getter = [=] { return settings->disableStories(); },
		.setter = [=](bool enabled) {
			AyraSettings::getInstance().setDisableStories(enabled);
			ShowRestartPrompt(controller);
		},
	});

	ayra.addSettingToggle({
		.id = u"ayra/disableOpenLinkWarning"_q,
		.title = tr::ayra_DisableOpenLinkWarning(),
		.getter = &AyraSettings::disableOpenLinkWarning,
		.setter = &AyraSettings::setDisableOpenLinkWarning,
	});

	ayra.addCollapsibleToggle({
		.id = u"ayra/similarChannels"_q,
		.title = tr::ayra_DisableSimilarChannels(),
		.checkboxes = {
			NestedEntry{
				tr::ayra_CollapseSimilarChannels(tr::now),
				[] { return AyraSettings::getInstance().collapseSimilarChannels(); },
				[](bool v) { AyraSettings::getInstance().setCollapseSimilarChannels(v); }
			},
			NestedEntry{
				tr::ayra_HideSimilarChannelsTab(tr::now),
				[] { return AyraSettings::getInstance().hideSimilarChannels(); },
				[](bool v) { AyraSettings::getInstance().setHideSimilarChannels(v); }
			}
		},
		.toggledWhenAll = true,
	});

	ayra.addSettingToggle({
		.id = u"ayra/disableNotificationsDelay"_q,
		.title = tr::ayra_DisableNotificationsDelay(),
		.getter = &AyraSettings::disableNotificationsDelay,
		.setter = &AyraSettings::setDisableNotificationsDelay,
	});

	ayra.addSectionDivider();

	const auto zalgoButton = builder.addButton({
		.id = u"ayra/filterZalgo"_q,
		.title = tr::ayra_FilterZalgo(),
		.st = &st::settingsButtonNoIcon,
		.toggled = rpl::single(settings->filterZalgo()),
	});
	if (zalgoButton) {
		zalgoButton->toggledValue(
		) | rpl::filter([=](bool enabled) {
			return (enabled != settings->filterZalgo());
		}) | rpl::on_next([=](bool enabled) {
			AyraSettings::getInstance().setFilterZalgo(enabled);
			ShowRestartPrompt(controller);
		}, zalgoButton->lifetime());
		ayra.addBetaBadge(zalgoButton);
	}

	ayra.addSettingToggle({
		.id = u"ayra/improveLinkPreviews"_q,
		.title = tr::ayra_ImproveLinkPreviews(),
		.getter = &AyraSettings::improveLinkPreviews,
		.setter = &AyraSettings::setImproveLinkPreviews,
	});
	ayra.addCollapsibleToggle({
		.id = u"ayra/confirmations"_q,
		.title = tr::ayra_ConfirmationsTitle(),
		.checkboxes = {
			NestedEntry{
				tr::ayra_StickerConfirmation(tr::now),
				[] { return AyraSettings::getInstance().stickerConfirmation(); },
				[](bool v) { AyraSettings::getInstance().setStickerConfirmation(v); }
			},
			NestedEntry{
				tr::ayra_GIFConfirmation(tr::now),
				[] { return AyraSettings::getInstance().gifConfirmation(); },
				[](bool v) { AyraSettings::getInstance().setGifConfirmation(v); }
			},
			NestedEntry{
				tr::ayra_VoiceConfirmation(tr::now),
				[] { return AyraSettings::getInstance().voiceConfirmation(); },
				[](bool v) { AyraSettings::getInstance().setVoiceConfirmation(v); }
			},
			NestedEntry{
				tr::ayra_RoundConfirmation(tr::now),
				[] { return AyraSettings::getInstance().roundConfirmation(); },
				[](bool v) { AyraSettings::getInstance().setRoundConfirmation(v); }
			}
		},
		.toggledWhenAll = false,
	});
	ayra.addSettingToggle({
		.id = u"ayra/showMessageSeconds"_q,
		.altIds = { u"ayra/formatTimeWithSeconds"_q },
		.title = tr::ayra_SettingsShowMessageSeconds(),
		.getter = &AyraSettings::showMessageSeconds,
		.setter = &AyraSettings::setShowMessageSeconds,
	});

	BuildShowPeerId(builder);

	ayra.addSectionDivider();

	builder.addSubsectionTitle(rpl::single(u"Webview"_q));

	ayra.addSettingToggle({
		.id = u"ayra/spoofWebviewAsAndroid"_q,
		.title = tr::ayra_SettingsSpoofWebviewAsAndroid(),
		.getter = &AyraSettings::spoofWebviewAsAndroid,
		.setter = &AyraSettings::setSpoofWebviewAsAndroid,
	});

	ayra.addCollapsibleToggle({
		.id = u"ayra/biggerWindow"_q,
		.title = tr::ayra_SettingsBiggerWindow(),
		.checkboxes = {
			NestedEntry{
				tr::ayra_SettingsIncreaseWebviewHeight(tr::now),
				[] { return AyraSettings::getInstance().increaseWebviewHeight(); },
				[](bool v) { AyraSettings::getInstance().setIncreaseWebviewHeight(v); }
			},
			NestedEntry{
				tr::ayra_SettingsIncreaseWebviewWidth(tr::now),
				[] { return AyraSettings::getInstance().increaseWebviewWidth(); },
				[](bool v) { AyraSettings::getInstance().setIncreaseWebviewWidth(v); }
			}
		},
		.toggledWhenAll = false,
	});
}

const auto kMeta = BuildHelper({
	.id = AyraGeneral::Id(),
	.parentId = AyraMain::Id(),
	.title = &tr::ayra_CategoryGeneral,
	.icon = &st::menuIconShowAll,
}, [](SectionBuilder &builder) {
	auto ayra = AyraSectionBuilder(builder);

	builder.addSkip();
	BuildQoLToggles(builder, ayra);
	builder.addSkip();
});

} // namespace

rpl::producer<QString> AyraGeneral::title() {
	return tr::ayra_CategoryGeneral();
}

AyraGeneral::AyraGeneral(
		QWidget *parent,
		not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

void AyraGeneral::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

Type AyraGeneralId() {
	return AyraGeneral::Id();
}

} // namespace Settings
