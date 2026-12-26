// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "ayra/ui/settings/settings_filters.h"

#include "lang_auto.h"
#include "ayra/data/ayra_database.h"
#include "ayra/features/filters/filters_cache_controller.h"
#include "ayra/ui/boxes/import_filters_box.h"
#include "ayra/ui/settings/filters/per_dialog_filter.h"
#include "ayra/ui/settings/filters/settings_filters_list.h"
#include "ayra/ui/settings/ayra_builder.h"
#include "ayra/ui/settings/settings_main.h"
#include "ayra/utils/telegram_helpers.h"
#include "ayra/ayra_settings.h"
#include "boxes/abstract_box.h"
#include "boxes/peer_list_box.h"
#include "core/application.h"
#include "inline_bots/bot_attach_web_view.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "ui/boxes/confirm_box.h"
#include "ui/widgets/menu/menu_add_action_callback.h"
#include "ui/widgets/buttons.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/vertical_list.h"
#include "window/window_controller.h"
#include "window/window_peer_menu.h"
#include "window/window_session_controller.h"

#include "styles/style_ayra_icons.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"

namespace Settings {

using namespace Builder;
using namespace AyraBuilder;

namespace {

void BuildFiltersSettings(SectionBuilder &builder) {
	const auto settings = &AyraSettings::getInstance();

	builder.addSkip();
	builder.addSubsectionTitle(tr::ayra_RegexFilters());

	const auto enabledButton = builder.addButton({
		.id = u"ayra/filtersEnabled"_q,
		.title = tr::ayra_RegexFiltersEnable(),
		.st = &st::settingsButtonNoIcon,
		.toggled = rpl::single(settings->filtersEnabled()),
	});
	if (enabledButton) {
		enabledButton->toggledValue(
		) | rpl::filter([=](bool enabled) {
			return (enabled != settings->filtersEnabled());
		}) | on_next([=](bool enabled) {
			AyraSettings::getInstance().setFiltersEnabled(enabled);
			FiltersCacheController::rebuildCache();
			FiltersCacheController::fireUpdate();
		}, enabledButton->lifetime());
	}

	const auto sharedButton = builder.addButton({
		.id = u"ayra/filtersEnabledInChats"_q,
		.altIds = { u"ayra/filtersInChats"_q },
		.title = tr::ayra_RegexFiltersEnableSharedInChats(),
		.st = &st::settingsButtonNoIcon,
		.toggled = rpl::single(settings->filtersEnabledInChats()),
	});
	if (sharedButton) {
		sharedButton->toggledValue(
		) | rpl::filter([=](bool enabled) {
			return (enabled != settings->filtersEnabledInChats());
		}) | on_next([=](bool enabled) {
			AyraSettings::getInstance().setFiltersEnabledInChats(enabled);
			FiltersCacheController::rebuildCache();
			FiltersCacheController::fireUpdate();
		}, sharedButton->lifetime());
	}

	const auto blockedButton = builder.addButton({
		.id = u"ayra/hideFromBlocked"_q,
		.title = tr::ayra_FiltersHideFromBlocked(),
		.st = &st::settingsButtonNoIcon,
		.toggled = rpl::single(settings->hideFromBlocked()),
	});
	if (blockedButton) {
		blockedButton->toggledValue(
		) | rpl::filter([=](bool enabled) {
			return (enabled != settings->hideFromBlocked());
		}) | on_next([=](bool enabled) {
			AyraSettings::getInstance().setHideFromBlocked(enabled);
			FiltersCacheController::rebuildCache();
			FiltersCacheController::fireUpdate();
		}, blockedButton->lifetime());
	}

	builder.addSkip();
}

void BuildShared(SectionBuilder &builder) {
	builder.addDivider();
	builder.addSkip();

	const auto controller = builder.controller();
	builder.addButton({
		.id = u"ayra/sharedFilters"_q,
		.title = tr::ayra_RegexFiltersShared(),
		.st = &st::settingsButtonNoIcon,
		.onClick = [=] {
			controller->dialogId = std::nullopt;
			controller->showExclude = false;
			controller->shadowBan = false;
			controller->showSettings(AyraFiltersList::Id());
		},
	});
}

void BuildShadowBan(SectionBuilder &builder) {
	const auto controller = builder.controller();

	builder.addButton({
		.id = u"ayra/shadowBanIds"_q,
		.altIds = { u"ayra/shadowBanList"_q },
		.title = tr::ayra_FiltersShadowBan(),
		.st = &st::settingsButtonNoIcon,
		.onClick = [=] {
			controller->dialogId = std::nullopt;
			controller->showExclude = false;
			controller->shadowBan = true;
			controller->showSettings(AyraFiltersList::Id());
		},
	});
}

void BuildPerDialog(SectionBuilder &builder) {
	builder.add([](const BuildContext &ctx) {
		v::match(ctx, [&](const WidgetContext &wctx) {
			if (!AyraDatabase::hasPerDialogFilters()) {
				return;
			}

			const auto container = wctx.container;
			const auto controller = wctx.controller;

			AddSkip(container);
			AddDivider(container);

			const auto ctrl = container->lifetime(
			).make_state<PerDialogFiltersListController>(
				&controller->session(),
				controller);

			auto list = object_ptr<Ui::PaddingWrap<PeerListContent>>(
				container,
				object_ptr<PeerListContent>(
					container,
					ctrl),
				QMargins(
					0,
					-st::peerListBox.padding.top(),
					0,
					-st::peerListBox.padding.bottom()));
			AddSkip(container);
			const auto content = container->add(std::move(list));
			AddSkip(container);
			const auto delegate = container->lifetime(
			).make_state<PeerListContentDelegateSimple>();
			delegate->setContent(content->entity());
			ctrl->setDelegate(delegate);
		}, [&](const SearchContext &) {
		});
	});
}

const auto kMeta = BuildHelper({
	.id = AyraFilters::Id(),
	.parentId = AyraMain::Id(),
	.title = &tr::ayra_CategoryFilters,
	.icon = &st::menuIconTagFilter,
}, [](SectionBuilder &builder) {
	BuildFiltersSettings(builder);
	BuildShared(builder);
	BuildShadowBan(builder);
	BuildPerDialog(builder);
});

} // namespace

rpl::producer<QString> AyraFilters::title() {
	return tr::ayra_CategoryFilters();
}

void AyraFilters::fillTopBarMenu(const Ui::Menu::MenuCallback &addAction) {
	const auto controller = this->controller();
	addAction(
		tr::ayra_FiltersMenuSelectChat(tr::now),
		[=] {
			auto types = InlineBots::PeerTypes();
			types |= InlineBots::PeerType::Bot;
			types |= InlineBots::PeerType::Group;
			types |= InlineBots::PeerType::Broadcast;

			Window::ShowChooseRecipientBox(
				controller,
				[=](not_null<Data::Thread*> thread) {
					const auto peer = thread->peer();
					controller->dialogId = getDialogIdFromPeer(peer);
					controller->showExclude = true;
					controller->shadowBan = false;
					controller->showSettings(AyraFiltersList::Id());
					return true;
				},
				tr::ayra_FiltersMenuSelectChat(),
				nullptr,
				types);
		},
		&st::menuIconSearch);
	addAction({ .isSeparator = true });
	addAction(
		tr::ayra_FiltersMenuImport(tr::now),
		[=] {
			controller->show(Box(Ui::FillImportFiltersBox, true));
		},
		&st::menuIconArchive);
	if (AyraDatabase::hasFilters()) {
		addAction(
			tr::ayra_FiltersMenuExport(tr::now),
			[=] {
				controller->show(Box(Ui::FillImportFiltersBox, false));
			},
			&st::menuIconUnarchive);
	}
	addAction({ .isSeparator = true });
	addAction({
		.text = tr::ayra_FiltersMenuClear(tr::now),
		.handler = [=] {
			const auto callback = [=](Fn<void()> &&close) {
				AyraDatabase::deleteAllFilters();
				AyraDatabase::deleteAllExclusions();
				FiltersCacheController::rebuildCache();
				FiltersCacheController::fireUpdate();
				close();
			};
			controller->show(Ui::MakeConfirmBox({
				.text = tr::ayra_FiltersClearPopupText(),
				.confirmed = callback,
				.confirmText = tr::ayra_FiltersClearPopupActionText(),
				.confirmStyle = &st::attentionBoxButton,
			}));
		},
		.icon = &st::menuIconClearAttention,
		.isAttention = true,
	});
}

AyraFilters::AyraFilters(
		QWidget *parent,
		not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

void AyraFilters::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

Type AyraFiltersId() {
	return AyraFilters::Id();
}

} // namespace Settings
