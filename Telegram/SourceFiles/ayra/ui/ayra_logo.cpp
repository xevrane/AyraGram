// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "ayra/ui/ayra_logo.h"

#include "ayra/ayra_features.h"
#include "ayra/ayra_settings.h"
#include "ui/rect.h"

#include "styles/style_ayra_styles.h"

#include <QSvgRenderer>

namespace AyraAssets {
namespace {

constexpr auto kLogoSize = 256;
constexpr auto kLogoPadding = 12;

QImage LastLoaded;
QImage LastLoadedPad;

[[nodiscard]] QString CurrentIcon() {
	return Ayra::Features::Get().icon.current();
}

[[nodiscard]] QImage CreateImage(
		const QString &name,
		const QSize resultImageSize,
		const int padding = 0) {
	const auto iconSize = resultImageSize.shrunkBy(
		QMargins(padding, padding, padding, padding));
	const auto iconRect = QRect(
		padding,
		padding,
		iconSize.width(),
		iconSize.height());

	const auto pngPath = u":/gui/art/ayra/"_q + name + u"/app.png"_q;
	if (QFile::exists(pngPath)) {
		const auto loaded = QImage(pngPath).scaled(
			iconSize * style::DevicePixelRatio(),
			Qt::KeepAspectRatio,
			Qt::SmoothTransformation);
		auto res = QImage(
			resultImageSize * style::DevicePixelRatio(),
			QImage::Format_ARGB32_Premultiplied);
		res.setDevicePixelRatio(style::DevicePixelRatio());
		res.fill(Qt::transparent);
		{
			auto p = QPainter(&res);
			p.drawImage(iconRect, loaded);
		}
		return res;
	}
	return {};
}

void LoadIcons() {
	if (LastLoaded.isNull()) {
		LastLoaded = CreateImage(CurrentIcon(), Size(kLogoSize));
		LastLoadedPad = CreateImage(
			CurrentIcon(),
			Size(kLogoSize),
			kLogoPadding);
	}
}

} // namespace

QString appIcoPath() {
	return cWorkingDir() + u"tdata/AyraGram-"_q + CurrentIcon() + u".ico"_q;
}

void loadAppIco() {
	const auto iconPath = appIcoPath();

	auto f = QFile(iconPath);
	if (f.exists()) {
		f.setPermissions(QFile::WriteOther);
		f.remove();
	}
	f.close();
	QFile::copy(
		u":/gui/art/ayra/"_q + CurrentIcon() + u"/app_icon.ico"_q,
		iconPath);
}

void reloadLogo() {
	LastLoaded = LastLoadedPad = QImage();
}

QImage logoPreview(const QString &name, int size) {
	return CreateImage(name, Size(size));
}

QImage currentAppLogo() {
	LoadIcons();
	return LastLoaded;
}

QImage currentAppLogoPad() {
	LoadIcons();
	return LastLoadedPad;
}

} // namespace AyraAssets
