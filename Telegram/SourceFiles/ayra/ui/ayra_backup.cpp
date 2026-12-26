// This file is part of AyraGram Desktop.
#include "ayra/ui/ayra_backup.h"

#include "ayra/ayra_features.h"
#include "ayra/ayra_settings.h"
#include "ayra/ui/ayra_ghost.h"
#include "ayra/ui/ayra_icon_picker.h"
#include "ayra/ui/settings/settings_ayra_utils.h"
#include "core/file_utilities.h"
#include "core/version.h"
#include "mainwidget.h"
#include "settings.h"
#include "ui/boxes/confirm_box.h"
#include "window/window_session_controller.h"

#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSaveFile>

namespace Ayra::Backup {
namespace {

constexpr auto kSizeLimit = 4 * 1024 * 1024;

[[nodiscard]] QString MainPath() {
	return cWorkingDir() + u"tdata/ayra_settings.json"_q;
}

[[nodiscard]] QJsonObject ReadJson(const QByteArray &bytes) {
	return QJsonDocument::fromJson(bytes).object();
}

[[nodiscard]] QByteArray ReadFile(const QString &path) {
	auto file = QFile(path);
	return (file.open(QIODevice::ReadOnly) && file.size() < kSizeLimit)
		? file.readAll()
		: QByteArray();
}

[[nodiscard]] bool WriteFile(const QString &path, const QJsonObject &data) {
	auto file = QSaveFile(path);
	return file.open(QIODevice::WriteOnly)
		&& (file.write(QJsonDocument(data).toJson()) > 0)
		&& file.commit();
}

} // namespace

void SaveToFile(not_null<Window::SessionController*> controller) {
	const auto name = u"AyraGram settings "_q
		+ QDate::currentDate().toString(Qt::ISODate)
		+ u".json"_q;
	FileDialog::GetWritePath(
		controller->content().get(),
		u"Save settings"_q,
		u"AyraGram settings (*.json)"_q,
		name,
		crl::guard(controller, [=](QString &&path) {
			if (path.isEmpty()) {
				return;
			}
			AyraSettings::save();
			const auto saved = WriteFile(path, {
				{ u"app"_q, u"AyraGram"_q },
				{ u"version"_q, QString::fromLatin1(AppVersionStr) },
				{ u"settings"_q, ReadJson(ReadFile(MainPath())) },
				{ u"features"_q, Features::ToJson() },
				{ u"ghost"_q, Ghost::ToJson() },
			});
			controller->showToast(saved
				? u"Your settings are saved."_q
				: u"Could not save the file there. Try another folder."_q);
		}));
}

void LoadFromFile(not_null<Window::SessionController*> controller) {
	const auto apply = [=](const QJsonObject &data) {
		const auto settings = data[u"settings"_q].toObject();
		if (!settings.isEmpty()) {
			if (!WriteFile(MainPath(), settings)) {
				controller->showToast(u"Could not load the settings."_q);
				return;
			}
			AyraSettings::load();
			AyraSettings::save();
		}
		Features::FromJson(data[u"features"_q].toObject());
		if (data[u"ghost"_q].isObject()) {
			Ghost::FromJson(data[u"ghost"_q].toObject());
		}
		ApplyAppIcon();
		Settings::ShowRestartPrompt(controller);
	};
	FileDialog::GetOpenPath(
		controller->content().get(),
		u"Load settings"_q,
		u"AyraGram settings (*.json)"_q,
		crl::guard(controller, [=](FileDialog::OpenResult &&result) {
			if (result.paths.isEmpty() && result.remoteContent.isEmpty()) {
				return;
			}
			const auto data = ReadJson(result.paths.isEmpty()
				? result.remoteContent
				: ReadFile(result.paths.front()));
			if (data[u"app"_q].toString() != u"AyraGram"_q) {
				controller->showToast(
					u"This is not a file with AyraGram settings."_q);
				return;
			}
			controller->show(Ui::MakeConfirmBox({
				.text = u"Replace your current AyraGram settings with the ones"
					" from this file? Your chats and accounts stay as they"
					" are."_q,
				.confirmed = [=](Fn<void()> &&close) {
					close();
					apply(data);
				},
				.confirmText = rpl::single(u"Replace"_q),
			}));
		}));
}

} // namespace Ayra::Backup
