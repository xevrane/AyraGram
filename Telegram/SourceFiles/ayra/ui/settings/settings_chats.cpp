// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "ayra/ui/settings/settings_chats.h"

#include "lang_auto.h"
#include "ayra/ui/boxes/edit_mark_box.h"
#include "ayra/ui/components/message_preview.h"
#include "ayra/ui/settings/ayra_builder.h"
#include "ayra/ui/settings/settings_ayra_utils.h"
#include "ayra/ui/settings/settings_main.h"
#include "ayra/ayra_settings.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"

#include "styles/style_ayra_icons.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"

#include <memory>

namespace Settings {

using namespace Builder;
using namespace AyraBuilder;

namespace {

struct PreviewState {
	MessagePreview *widget = nullptr;
};

using ContextMenuSetter = void (AyraSettings::*)(ContextMenuVisibility);

[[nodiscard]] Fn<void(int)> SetContextMenuVisibility(
		ContextMenuSetter setter) {
	return [=](int index) {
		(AyraSettings::getInstance().*setter)(
			static_cast<ContextMenuVisibility>(index));
	};
}

void BuildStickersAndEmoji(SectionBuilder &builder, AyraSectionBuilder &ayra) {
	builder.addSubsectionTitle(tr::lng_settings_stickers_emoji());

	ayra.addSettingToggle({
		.id = u"ayra/showOnlyAddedEmojisAndStickers"_q,
		.title = tr::ayra_ShowOnlyAddedEmojisAndStickers(),
		.getter = &AyraSettings::showOnlyAddedEmojisAndStickers,
		.setter = &AyraSettings::setShowOnlyAddedEmojisAndStickers,
	});

	ayra.addSettingToggle({
		.id = u"ayra/unlimitedRecentStickers"_q,
		.altIds = { u"ayra/recentStickersCount"_q },
		.title = tr::ayra_SettingsUnlimitedRecentStickers(),
		.getter = &AyraSettings::unlimitedRecentStickers,
		.setter = &AyraSettings::setUnlimitedRecentStickers,
	});

	ayra.addCollapsibleToggle({
		.id = u"ayra/hideReactions"_q,
		.title = tr::ayra_HideReactions(),
		.checkboxes = {
			NestedEntry{
				tr::ayra_HideReactionsInChannels(tr::now),
				[] { return !AyraSettings::getInstance().showChannelReactions(); },
				[](bool v) { AyraSettings::getInstance().setShowChannelReactions(!v); }
			},
			NestedEntry{
				tr::ayra_HideReactionsInGroups(tr::now),
				[] { return !AyraSettings::getInstance().showGroupReactions(); },
				[](bool v) { AyraSettings::getInstance().setShowGroupReactions(!v); }
			},
			NestedEntry{
				tr::ayra_HideReactionsInPrivateChats(tr::now),
				[] { return !AyraSettings::getInstance().showPrivateChatReactions(); },
				[](bool v) { AyraSettings::getInstance().setShowPrivateChatReactions(!v); }
			}
		},
		.toggledWhenAll = false,
	});

	ayra.addSectionDivider();
}

void BuildGroupsAndChannels(SectionBuilder &builder, AyraSectionBuilder &ayra) {
	const auto settings = &AyraSettings::getInstance();

	builder.addSubsectionTitle(tr::lng_premium_double_limits_subtitle_channels());

	static constexpr auto kBottomButtons = std::array{
		ChannelBottomButton::Hidden,
		ChannelBottomButton::AddToNews,
		ChannelBottomButton::MuteUnmute,
		ChannelBottomButton::DiscussWithFallback,
	};
	const auto bottomButton = ranges::find(
		kBottomButtons,
		settings->channelBottomButton());
	ayra.addChooseButton({
		.id = u"ayra/channelBottomButton"_q,
		.altIds = { u"ayra/bottomButton"_q },
		.title = tr::ayra_ChannelBottomButton(),
		.boxTitle = tr::ayra_ChannelBottomButton(),
		.initialSelection = int(bottomButton - kBottomButtons.begin()),
		.options = {
			tr::ayra_ChannelBottomButtonHide(tr::now),
			tr::lng_channel_add_to_news(tr::now),
			tr::ayra_ChannelBottomButtonMute(tr::now),
			tr::ayra_ChannelBottomButtonDiscuss(tr::now),
		},
		.setter = [](int index) {
			AyraSettings::getInstance().setChannelBottomButton(
				kBottomButtons[index]);
		},
	});

	ayra.addSettingToggle({
		.id = u"ayra/quickAdminShortcuts"_q,
		.title = tr::ayra_QuickAdminShortcuts(),
		.getter = &AyraSettings::quickAdminShortcuts,
		.setter = &AyraSettings::setQuickAdminShortcuts,
	});
	ayra.addSettingToggle({
		.id = u"ayra/disableGreetingSticker"_q,
		.title = tr::ayra_DisableGreetingSticker(),
		.getter = &AyraSettings::disableGreetingSticker,
		.setter = &AyraSettings::setDisableGreetingSticker,
	});
	ayra.addSettingToggle({
		.id = u"ayra/autoRunWidgets"_q,
		.title = tr::ayra_AutoRunWidgets(),
		.getter = &AyraSettings::autoRunWidgets,
		.setter = &AyraSettings::setAutoRunWidgets,
	});
	ayra.addSettingToggle({
		.id = u"ayra/showMessageShot"_q,
		.title = tr::ayra_SettingsShowMessageShot(),
		.getter = &AyraSettings::showMessageShot,
		.setter = &AyraSettings::setShowMessageShot,
	});

	builder.addSkip();
	builder.addDividerText(tr::ayra_SettingsShowMessageShotDescription());
	builder.addSkip();
}

void BuildMarks(
		SectionBuilder &builder,
		AyraSectionBuilder &ayra,
		std::shared_ptr<PreviewState> previewState) {
	const auto settings = &AyraSettings::getInstance();
	const auto controller = builder.controller();

	builder.addSubsectionTitle(tr::lng_settings_messages());

	builder.add([=](const WidgetContext &ctx) -> SectionBuilder::WidgetToAdd {
		auto preview = object_ptr<MessagePreview>(ctx.container, controller);
		previewState->widget = preview.data();
		return {
			.widget = std::move(preview),
			.margin = style::margins(
				0,
				st::defaultVerticalListSkip,
				0,
				st::settingsPrivacySkipTop),
		};
	});

	ayra.addSettingToggle({
		.id = u"ayra/replaceBottomInfoWithIcons"_q,
		.altIds = { u"ayra/replaceEditedWithIcon"_q },
		.title = tr::ayra_ReplaceMarksWithIcons(),
		.getter = &AyraSettings::replaceBottomInfoWithIcons,
		.setter = &AyraSettings::setReplaceBottomInfoWithIcons,
	});

	builder.scope([&] {
		builder.addButton({
			.id = u"ayra/deletedMark"_q,
			.title = tr::ayra_DeletedMarkText(),
			.st = &st::settingsButtonNoIcon,
			.label = AyraSettings::getInstance().deletedMarkValue(),
			.onClick = [=] {
				controller->show(Box<EditMarkBox>(
					tr::ayra_DeletedMarkText(),
					settings->deletedMark(),
					u"🧹"_q,
					[=](const QString &value) {
						AyraSettings::getInstance().setDeletedMark(value);
					}));
			},
		});

		builder.addButton({
			.id = u"ayra/editedMark"_q,
			.title = tr::ayra_EditedMarkText(),
			.st = &st::settingsButtonNoIcon,
			.label = AyraSettings::getInstance().editedMarkValue(),
			.onClick = [=] {
				controller->show(Box<EditMarkBox>(
					tr::ayra_EditedMarkText(),
					settings->editedMark(),
					tr::lng_edited(tr::now),
					[=](const QString &value) {
						AyraSettings::getInstance().setEditedMark(value);
					}));
			},
		});
	}, AyraSettings::getInstance().replaceBottomInfoWithIconsValue()
		| rpl::map([](bool v) { return !v; }));

	ayra.addSettingToggle({
		.id = u"ayra/removeMessageTail"_q,
		.title = tr::ayra_RemoveMessageTail(),
		.getter = &AyraSettings::removeMessageTail,
		.setter = &AyraSettings::setRemoveMessageTail,
	});
	ayra.addSettingToggle({
		.id = u"ayra/showForwardsCount"_q,
		.title = tr::ayra_ShowForwardsCount(),
		.getter = &AyraSettings::showForwardsCount,
		.setter = &AyraSettings::setShowForwardsCount,
	});

	ayra.addSettingToggle({
		.id = u"ayra/hideFastShare"_q,
		.altIds = { u"ayra/hideShareButton"_q },
		.title = tr::ayra_HideShareButton(),
		.getter = &AyraSettings::hideFastShare,
		.setter = &AyraSettings::setHideFastShare,
	});
	ayra.addSettingToggle({
		.id = u"ayra/simpleQuotesAndReplies"_q,
		.altIds = { u"ayra/disableColorfulReplies"_q, u"ayra/replyElements"_q },
		.title = tr::ayra_SimpleQuotesAndReplies(),
		.getter = &AyraSettings::simpleQuotesAndReplies,
		.setter = &AyraSettings::setSimpleQuotesAndReplies,
	});

	const auto semiTransparent = ayra.addSettingToggle({
		.id = u"ayra/semiTransparentDeletedMessages"_q,
		.altIds = { u"ayra/translucentDeletedMessages"_q },
		.title = tr::ayra_SemiTransparentDeletedMessages(),
		.getter = &AyraSettings::semiTransparentDeletedMessages,
		.setter = &AyraSettings::setSemiTransparentDeletedMessages,
	});
	if (semiTransparent) {
		ayra.addBetaBadge(semiTransparent);
	}

	ayra.addSectionDivider();
}

void BuildWideMessagesMultiplier(
		SectionBuilder &builder,
		AyraSectionBuilder &ayra,
		std::shared_ptr<PreviewState> previewState) {
	const auto settings = &AyraSettings::getInstance();

	constexpr auto kMinSize = 1.00;
	constexpr auto kStep = 0.05;

	const auto valueToIndex = [=](double value) {
		return static_cast<int>(std::round((value - kMinSize) / kStep));
	};

	const auto controller = builder.controller();
	ayra.addSlider({
		.id = u"ayra/messageBubbleRadius"_q,
		.title = tr::ayra_MessageBubbleRadius(),
		.steps = 17,
		.current = settings->messageBubbleRadius(),
		.indexToValue = [](int index) { return index; },
		.onChanged = [=](int index) {
			if (previewState->widget) {
				previewState->widget->setBubbleRadius(index);
			}
		},
		.onFinalChanged = [=](int index) {
			if (previewState->widget) {
				previewState->widget->setBubbleRadius(index);
			}
			AyraSettings::getInstance().setMessageBubbleRadius(index);
			ShowRestartPrompt(controller);
		},
		.formatLabel = [](int index) {
			return QString::number(index);
		},
	});

	ayra.addSectionDivider();

	ayra.addSlider({
		.id = u"ayra/wideMultiplier"_q,
		.title = tr::ayra_SettingsWideMultiplier(),
		.steps = 61, // (4.00 - 1.00) / 0.05 + 1
		.current = valueToIndex(settings->wideMultiplier()),
		.indexToValue = [](int index) { return index; },
		.onChanged = nullptr,
		.onFinalChanged = [=](int index) {
			AyraSettings::getInstance().setWideMultiplier(
				kMinSize + index * kStep);
			ShowRestartPrompt(controller);
		},
		.formatLabel = [=](int index) {
			return QString::number(kMinSize + index * kStep, 'f', 2);
		},
	});

	builder.addSkip();
	builder.addDividerText(tr::ayra_SettingsWideMultiplierDescription());
	builder.addSkip();
}

void BuildContextMenuElements(SectionBuilder &builder, AyraSectionBuilder &ayra) {
	const auto settings = &AyraSettings::getInstance();

	builder.addSubsectionTitle(tr::ayra_ContextMenuElementsHeader());

	const auto options = std::vector{
		tr::ayra_SettingsContextMenuItemHidden(tr::now),
		tr::ayra_SettingsContextMenuItemShown(tr::now),
		tr::ayra_SettingsContextMenuItemExtended(tr::now),
	};

	ayra.addChooseButton({
		.id = u"ayra/showReactionsPanelInContextMenu"_q,
		.title = tr::ayra_SettingsContextMenuReactionsPanel(),
		.boxTitle = tr::ayra_SettingsContextMenuTitle(),
		.initialSelection = static_cast<int>(settings->showReactionsPanelInContextMenu()),
		.options = options,
		.setter = SetContextMenuVisibility(
			&AyraSettings::setShowReactionsPanelInContextMenu),
		.icon = { &st::menuIconReactions },
	});
	ayra.addChooseButton({
		.id = u"ayra/showViewsPanelInContextMenu"_q,
		.title = tr::ayra_SettingsContextMenuViewsPanel(),
		.boxTitle = tr::ayra_SettingsContextMenuTitle(),
		.initialSelection = static_cast<int>(settings->showViewsPanelInContextMenu()),
		.options = options,
		.setter = SetContextMenuVisibility(
			&AyraSettings::setShowViewsPanelInContextMenu),
		.icon = { &st::menuIconShowInChat },
	});
	ayra.addChooseButton({
		.id = u"ayra/showHideMessageInContextMenu"_q,
		.title = tr::ayra_ContextHideMessage(),
		.boxTitle = tr::ayra_SettingsContextMenuTitle(),
		.initialSelection = static_cast<int>(settings->showHideMessageInContextMenu()),
		.options = options,
		.setter = SetContextMenuVisibility(
			&AyraSettings::setShowHideMessageInContextMenu),
		.icon = { &st::menuIconClear },
	});
	ayra.addChooseButton({
		.id = u"ayra/showUserMessagesInContextMenu"_q,
		.title = tr::ayra_UserMessagesMenuText(),
		.boxTitle = tr::ayra_SettingsContextMenuTitle(),
		.initialSelection = static_cast<int>(settings->showUserMessagesInContextMenu()),
		.options = options,
		.setter = SetContextMenuVisibility(
			&AyraSettings::setShowUserMessagesInContextMenu),
		.icon = { &st::menuIconTTL },
	});
	ayra.addChooseButton({
		.id = u"ayra/showMessageDetailsInContextMenu"_q,
		.title = tr::ayra_MessageDetailsPC(),
		.boxTitle = tr::ayra_SettingsContextMenuTitle(),
		.initialSelection = static_cast<int>(settings->showMessageDetailsInContextMenu()),
		.options = options,
		.setter = SetContextMenuVisibility(
			&AyraSettings::setShowMessageDetailsInContextMenu),
		.icon = { &st::menuIconInfo },
	});
	ayra.addChooseButton({
		.id = u"ayra/showRepeatMessageInContextMenu"_q,
		.title = tr::ayra_RepeatMessage(),
		.boxTitle = tr::ayra_SettingsContextMenuTitle(),
		.initialSelection = static_cast<int>(settings->showRepeatMessageInContextMenu()),
		.options = options,
		.setter = SetContextMenuVisibility(
			&AyraSettings::setShowRepeatMessageInContextMenu),
		.icon = { &st::ayraRepeatMenuIcon },
	});
	if (settings->filtersEnabled()) {
		ayra.addChooseButton({
			.id = u"ayra/showAddFilterInContextMenu"_q,
			.title = tr::ayra_RegexFilterQuickAdd(),
			.boxTitle = tr::ayra_SettingsContextMenuTitle(),
			.initialSelection = static_cast<int>(settings->showAddFilterInContextMenu()),
			.options = options,
			.setter = SetContextMenuVisibility(
				&AyraSettings::setShowAddFilterInContextMenu),
			.icon = { &st::menuIconAddToFolder },
		});
	}

	builder.addSkip();
	builder.addDividerText(tr::ayra_SettingsContextMenuDescription());
	builder.addSkip();
}

void BuildMessageFieldElements(SectionBuilder &builder, AyraSectionBuilder &ayra) {
	builder.addSubsectionTitle(tr::ayra_MessageFieldElementsHeader());

	ayra.addSettingToggle({
		.id = u"ayra/showAttachButtonInMessageField"_q,
		.title = tr::ayra_MessageFieldElementAttach(),
		.getter = &AyraSettings::showAttachButtonInMessageField,
		.setter = &AyraSettings::setShowAttachButtonInMessageField,
		.icon = { &st::messageFieldAttachIcon },
	});
	ayra.addSettingToggle({
		.id = u"ayra/showCommandsButtonInMessageField"_q,
		.title = tr::ayra_MessageFieldElementCommands(),
		.getter = &AyraSettings::showCommandsButtonInMessageField,
		.setter = &AyraSettings::setShowCommandsButtonInMessageField,
		.icon = { &st::messageFieldCommandsIcon },
	});
	ayra.addSettingToggle({
		.id = u"ayra/showAutoDeleteButtonInMessageField"_q,
		.title = tr::ayra_MessageFieldElementTTL(),
		.getter = &AyraSettings::showAutoDeleteButtonInMessageField,
		.setter = &AyraSettings::setShowAutoDeleteButtonInMessageField,
		.icon = { &st::messageFieldTTLIcon },
	});
	ayra.addSettingToggle({
		.id = u"ayra/showEmojiButtonInMessageField"_q,
		.title = tr::ayra_MessageFieldElementEmoji(),
		.getter = &AyraSettings::showEmojiButtonInMessageField,
		.setter = &AyraSettings::setShowEmojiButtonInMessageField,
		.icon = { &st::messageFieldEmojiIcon },
	});
	ayra.addSettingToggle({
		.id = u"ayra/showMicrophoneButtonInMessageField"_q,
		.title = tr::ayra_MessageFieldElementVoice(),
		.getter = &AyraSettings::showMicrophoneButtonInMessageField,
		.setter = &AyraSettings::setShowMicrophoneButtonInMessageField,
		.icon = { &st::messageFieldVoiceIcon },
	});
	ayra.addSettingToggle({
		.id = u"ayra/showGiftButtonInMessageField"_q,
		.title = tr::lng_profile_action_short_gift(),
		.getter = &AyraSettings::showGiftButtonInMessageField,
		.setter = &AyraSettings::setShowGiftButtonInMessageField,
		.icon = { &st::settingsButtonIconGift },
	});
	ayra.addSettingToggle({
		.id = u"ayra/showAiEditorButtonInMessageField"_q,
		.title = tr::lng_ai_compose_title(),
		.getter = &AyraSettings::showAiEditorButtonInMessageField,
		.setter = &AyraSettings::setShowAiEditorButtonInMessageField,
		.icon = { &st::messageFieldCocoonAiIcon },
	});

	ayra.addSectionDivider();
}

void BuildMessageFieldPopups(SectionBuilder &builder, AyraSectionBuilder &ayra) {
	builder.addSubsectionTitle(tr::ayra_MessageFieldPopupsHeader());

	ayra.addSettingToggle({
		.id = u"ayra/showAttachPopup"_q,
		.title = tr::ayra_MessageFieldElementAttach(),
		.getter = &AyraSettings::showAttachPopup,
		.setter = &AyraSettings::setShowAttachPopup,
		.icon = { &st::messageFieldAttachIcon },
	});
	ayra.addSettingToggle({
		.id = u"ayra/showEmojiPopup"_q,
		.title = tr::ayra_MessageFieldElementEmoji(),
		.getter = &AyraSettings::showEmojiPopup,
		.setter = &AyraSettings::setShowEmojiPopup,
		.icon = { &st::messageFieldEmojiIcon },
	});
}

const auto kMeta = BuildHelper({
	.id = AyraChats::Id(),
	.parentId = AyraMain::Id(),
	.title = &tr::ayra_CategoryChats,
	.icon = &st::menuIconChatBubble,
}, [](SectionBuilder &builder) {
	auto ayra = AyraSectionBuilder(builder);
	const auto previewState = std::make_shared<PreviewState>();

	builder.addSkip();
	BuildStickersAndEmoji(builder, ayra);
	BuildGroupsAndChannels(builder, ayra);
	BuildMarks(builder, ayra, previewState);
	BuildWideMessagesMultiplier(builder, ayra, previewState);
	BuildContextMenuElements(builder, ayra);
	BuildMessageFieldElements(builder, ayra);
	BuildMessageFieldPopups(builder, ayra);
	builder.addSkip();
});

} // namespace

rpl::producer<QString> AyraChats::title() {
	return tr::ayra_CategoryChats();
}

AyraChats::AyraChats(
		QWidget *parent,
		not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

void AyraChats::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

Type AyraChatsId() {
	return AyraChats::Id();
}

} // namespace Settings
