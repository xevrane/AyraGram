// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "ayra/ayra_infra.h"

#include "ayra/data/ayra_database.h"
#include "ayra/features/translator/ayra_translator.h"
#include "ayra/ui/ayra_logo.h"
#include "ayra/ui/ayra_updater.h"
#include "ayra/ayra_settings.h"
#include "ayra/ayra_ui_settings.h"
#include "ayra/ayra_worker.h"
#include "ui/chat/chat_style_radius.h"

#ifdef Q_OS_WIN
#include "ayra/utils/windows_utils.h"
#endif // Q_OS_WIN

namespace AyraInfra {
namespace {

void InitUiSettings() {
	const auto &settings = AyraSettings::getInstance();

	AyraUiSettings::setMonoFont(settings.monoFont());
	AyraUiSettings::setWideMultiplier(settings.wideMultiplier());
	AyraUiSettings::setMaterialSwitches(settings.materialSwitches());
	AyraUiSettings::setAvatarCorners(settings.avatarCorners());
	Ui::SetAppliedBubbleRadius(settings.messageBubbleRadius());
}

void InitDatabase() {
	AyraDatabase::initialize();
}

void InitWorker() {
	AyraWorker::initialize();
}

void InitTranslator() {
	Ayra::Translator::TranslateManager::init();
}

void InitIcon() {
#ifdef Q_OS_WIN
	AyraAssets::loadAppIco();
	reloadAppIconFromTaskBar();
#endif
}

} // namespace

void init() {
	InitDatabase();
	InitUiSettings();
	InitIcon();
	InitWorker();
	InitTranslator();
	Ayra::Updater::Start();
}

} // namespace AyraInfra
