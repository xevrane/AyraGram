// This file is part of AyraGram Desktop.
#include "ayra/ui/ayra_updater.h"

#include "ayra/ayra_features.h"
#include "ayra/ayra_settings.h"
#include "base/openssl_help.h"
#include "base/timer.h"
#include "base/unixtime.h"
#include "base/zlib_help.h"
#include "core/application.h"
#include "core/file_utilities.h"
#include "core/version.h"
#include "settings.h"
#include "ui/boxes/confirm_box.h"
#include "window/window_controller.h"

#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QRegularExpression>
#include <QtCore/QSaveFile>
#include <QtCore/QSettings>
#include <QtCore/QTimer>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>

namespace Ayra::Updater {
namespace {

constexpr auto kApi
	= "https://api.github.com/repos/xevrane/AyraGram/releases/latest"_cs;
constexpr auto kFiles
	= "https://github.com/xevrane/AyraGram/releases/download/"_cs;
constexpr auto kPage
	= "https://github.com/xevrane/AyraGram/releases/latest"_cs;
constexpr auto kPlatform = "windows-x64"_cs;
constexpr auto kFolder = "AyraGram/"_cs; // Inside the zip.
constexpr auto kManifest = "AyraGram/update.txt"_cs;
constexpr auto kExe = "AyraGram.exe"_cs;

constexpr auto kFirstCheckDelay = 40 * crl::time(1000);
constexpr auto kTimerStep = 30 * 60 * crl::time(1000);
constexpr auto kCheckEach = TimeId(6 * 60 * 60);
constexpr auto kShowEach = TimeId(24 * 60 * 60);
constexpr auto kTimeout = 30 * 1000;
constexpr auto kAnswerLimit = 2 * 1024 * 1024;
constexpr auto kZipLimit = int64(500) * 1024 * 1024;
constexpr auto kFileLimit = int64(1024) * 1024 * 1024;
constexpr auto kManifestLimit = 256 * 1024;
constexpr auto kChunk = 1024 * 1024;
constexpr auto kNotesCount = 8;

// Ed25519. The private half never leaves the computer of the maintainer.
constexpr uchar kPublicKey[] = {
	0x04, 0x54, 0xa9, 0x46, 0xdd, 0x05, 0xf1, 0x9a,
	0x64, 0x46, 0x48, 0x80, 0xc1, 0x5d, 0xfe, 0xa6,
	0x01, 0x03, 0x52, 0x24, 0xbb, 0xcc, 0x9a, 0xe0,
	0x53, 0x85, 0xc4, 0x6b, 0x3f, 0x36, 0x81, 0xd4,
};

struct Release {
	QString version;
	int number = 0;
	QStringList notes;
	QString url;
	QByteArray sha256; // Hex.
	int64 size = 0;
};

struct Pending {
	QString version;
	QStringList files; // The exe is the last one.
	bool agreed = false;
};

// Both are used after the application object is gone.
[[nodiscard]] Pending &PendingUpdate() {
	static const auto result = new Pending();
	return *result;
}

[[nodiscard]] QString Folder() {
	// Beside the exe, because files can only be swapped on the same disk.
	return cExeDir() + u"tupdates/ayra/"_q;
}

[[nodiscard]] QString MemoryPath() {
	return cWorkingDir() + u"tdata/ayra_update.json"_q;
}

[[nodiscard]] QString TestServer() {
	// Only for a server on the same computer. The signature is still checked.
	static const auto result = [] {
		const auto value = qEnvironmentVariable("AYRA_UPDATE_TEST");
		return value.startsWith(u"http://127.0.0.1:"_q) ? value : QString();
	}();
	return result;
}

// "7.5.3" is 7005003, like AppVersion.
[[nodiscard]] int VersionNumber(const QString &version) {
	static const auto expression = QRegularExpression(
		u"^(\\d{1,3})\\.(\\d{1,3})(?:\\.(\\d{1,3}))?$"_q);
	const auto match = expression.match(version);
	return match.hasMatch()
		? (match.captured(1).toInt() * 1000000
			+ match.captured(2).toInt() * 1000
			+ match.captured(3).toInt())
		: 0;
}

[[nodiscard]] QStringList ParseNotes(const QString &body) {
	static const auto link = QRegularExpression(
		u"\\[([^\\]]*)\\]\\([^)]*\\)"_q);
	auto result = QStringList();
	auto inside = false;
	for (const auto &full : body.split('\n')) {
		const auto line = full.trimmed();
		if (line.startsWith('#')) {
			if (inside) {
				break;
			}
			inside = line.contains(u"new"_q, Qt::CaseInsensitive);
		} else if (inside
			&& (line.startsWith(u"- "_q) || line.startsWith(u"* "_q))) {
			auto text = line.mid(2).trimmed();
			text.replace(link, u"\\1"_q).remove(u"**"_q).remove('`');
			result.push_back(text.left(160));
			if (result.size() == kNotesCount) {
				break;
			}
		}
	}
	return result;
}

[[nodiscard]] std::optional<Release> ParseRelease(const QByteArray &bytes) {
	const auto data = QJsonDocument::fromJson(bytes).object();
	auto result = Release();
	result.version = data[u"tag_name"_q].toString();
	if (result.version.startsWith('v')) {
		result.version = result.version.mid(1);
	}
	result.number = VersionNumber(result.version);
	if (!result.number) {
		return {};
	}
	result.notes = ParseNotes(data[u"body"_q].toString());
	const auto name = u"AyraGram-%1-%2-portable.zip"_q.arg(
		result.version,
		kPlatform.utf16());
	const auto prefix = TestServer().isEmpty()
		? kFiles.utf16()
		: TestServer();
	for (const auto &value : data[u"assets"_q].toArray()) {
		const auto asset = value.toObject();
		const auto url = asset[u"browser_download_url"_q].toString();
		const auto digest = asset[u"digest"_q].toString();
		if (asset[u"name"_q].toString() == name
			&& url.startsWith(prefix)
			&& digest.startsWith(u"sha256:"_q)) {
			result.url = url;
			result.sha256 = digest.mid(7).toLatin1().toLower();
			result.size = int64(asset[u"size"_q].toDouble());
		}
	}
	return result;
}

[[nodiscard]] bool SignatureIsOurs(
		const QByteArray &data,
		const QByteArray &signature) {
	const auto key = EVP_PKEY_new_raw_public_key(
		EVP_PKEY_ED25519,
		nullptr,
		kPublicKey,
		sizeof(kPublicKey));
	const auto context = EVP_MD_CTX_new();
	const auto guard = gsl::finally([&] {
		EVP_MD_CTX_free(context);
		EVP_PKEY_free(key);
	});
	return key
		&& context
		&& (signature.size() == 64)
		&& (EVP_DigestVerifyInit(context, nullptr, nullptr, nullptr, key) == 1)
		&& (EVP_DigestVerify(
			context,
			reinterpret_cast<const uchar*>(signature.constData()),
			signature.size(),
			reinterpret_cast<const uchar*>(data.constData()),
			data.size()) == 1);
}

[[nodiscard]] bool SafePath(const QString &path) {
	static const auto expression = QRegularExpression(
		u"^[A-Za-z0-9_\\-]+(\\.[A-Za-z0-9_\\-]+)*"
		"(/[A-Za-z0-9_\\-]+(\\.[A-Za-z0-9_\\-]+)*)*$"_q);
	return expression.match(path).hasMatch()
		&& !path.startsWith(u"tdata"_q, Qt::CaseInsensitive)
		&& !path.startsWith(u"tupdates"_q, Qt::CaseInsensitive);
}

[[nodiscard]] bool Unpack(
		zlib::FileToRead &zip,
		const QString &path,
		const QByteArray &sha256) {
	const auto name = (kFolder.utf16() + path).toUtf8();
	if (zip.locateFile(name.constData(), zlib::kCaseSensitive) != UNZ_OK
		|| zip.openCurrentFile() != UNZ_OK) {
		return false;
	}
	const auto full = Folder() + u"new/"_q + path;
	auto file = QFile(full);
	if (!QDir().mkpath(QFileInfo(full).absolutePath())
		|| !file.open(QIODevice::WriteOnly)) {
		return false;
	}
	auto hash = QCryptographicHash(QCryptographicHash::Sha256);
	auto buffer = QByteArray(kChunk, Qt::Uninitialized);
	auto total = int64(0);
	while (true) {
		const auto read = zip.readCurrentFile(buffer.data(), kChunk);
		if (read < 0 || zip.error() != UNZ_OK) {
			return false;
		} else if (!read) {
			break;
		}
		total += read;
		if (total > kFileLimit || file.write(buffer.constData(), read) != read) {
			return false;
		}
		hash.addData(QByteArrayView(buffer.constData(), read));
	}
	return (zip.closeCurrentFile() == UNZ_OK)
		&& file.flush()
		&& (hash.result().toHex() == sha256);
}

// Returns the checked files, or nothing if anything is wrong.
[[nodiscard]] QStringList Prepare(const Release &release) {
	auto file = QFile(Folder() + u"update.zip"_q);
	if (!file.open(QIODevice::ReadOnly) || file.size() > kZipLimit) {
		return {};
	}
	const auto bytes = file.readAll();
	file.close();
	if (QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex()
		!= release.sha256) {
		LOG(("Update Error: the file is damaged."));
		return {};
	}
	auto zip = zlib::FileToRead(bytes);
	const auto manifest = zip.readFileContent(
		kManifest.utf8().constData(),
		zlib::kCaseSensitive,
		kManifestLimit);
	const auto line = manifest.indexOf('\n');
	const auto signature = QByteArray::fromBase64(manifest.left(line));
	const auto json = manifest.mid(line + 1);
	if (line <= 0 || !SignatureIsOurs(json, signature)) {
		LOG(("Update Error: the signature is wrong."));
		return {};
	}
	const auto data = QJsonDocument::fromJson(json).object();
	if (data[u"app"_q].toString() != u"AyraGram"_q
		|| data[u"platform"_q].toString() != kPlatform.utf16()
		|| data[u"version"_q].toInt() != release.number
		|| release.number <= AppVersion) {
		LOG(("Update Error: this is another version."));
		return {};
	}
	const auto files = data[u"files"_q].toObject();
	auto result = QStringList();
	for (auto i = files.begin(); i != files.end(); ++i) {
		if (!SafePath(i.key())
			|| !Unpack(zip, i.key(), i.value().toString().toLatin1())) {
			LOG(("Update Error: could not unpack %1.").arg(i.key()));
			return {};
		} else if (i.key() != kExe.utf16()) {
			result.push_back(i.key());
		}
	}
	if (!files.contains(kExe.utf16())) {
		return {};
	}
	result.push_back(kExe.utf16());
	return result;
}

class Manager final : public QObject {
public:
	explicit Manager(QObject *parent);

	[[nodiscard]] rpl::producer<Status> value() const {
		return _status.value();
	}
	void act(not_null<Window::Controller*> window);

private:
	void checkByTimer();
	void check(base::weak_ptr<Window::Controller> window);
	void checked(
		const QByteArray &bytes,
		base::weak_ptr<Window::Controller> window);
	void showFound(not_null<Window::Controller*> window);
	void showFoundByTimer();
	void showReady(not_null<Window::Controller*> window);
	void load(base::weak_ptr<Window::Controller> window);
	void prepare(base::weak_ptr<Window::Controller> window);
	void stop();
	void failed(
		base::weak_ptr<Window::Controller> window,
		const QString &text);
	void setStage(Stage stage, int percent = 0);

	void readMemory();
	void saveMemory();

	QNetworkAccessManager _network;
	QPointer<QNetworkReply> _reply;
	base::Timer _timer;
	rpl::variable<Status> _status;
	Release _release;
	TimeId _checked = 0;
	TimeId _shown = 0;

};

[[nodiscard]] QNetworkRequest Request(const QString &url) {
	auto result = QNetworkRequest(QUrl(url));
	result.setHeader(QNetworkRequest::UserAgentHeader, u"AyraGram"_q);
	result.setAttribute(
		QNetworkRequest::RedirectPolicyAttribute,
		QNetworkRequest::NoLessSafeRedirectPolicy);
	result.setTransferTimeout(kTimeout);
	return result;
}

Manager::Manager(QObject *parent)
: QObject(parent)
, _timer([=] { checkByTimer(); }) {
	readMemory();
	_timer.callOnce(kFirstCheckDelay);

	// What the last update left. The old app may need a moment to close.
	QTimer::singleShot(kFirstCheckDelay / 2, this, [=] {
		const auto stage = _status.current().stage;
		if (stage != Stage::Loading
			&& stage != Stage::Preparing
			&& stage != Stage::Ready) {
			QDir(Folder()).removeRecursively();
		}
	});
}

void Manager::checkByTimer() {
	_timer.callOnce(kTimerStep);

	const auto stage = _status.current().stage;
	if (stage == Stage::Found) {
		showFoundByTimer();
	}
	const auto now = base::unixtime::now();
	const auto busy = (stage == Stage::Checking)
		|| (stage == Stage::Loading)
		|| (stage == Stage::Preparing)
		|| (stage == Stage::Ready);
	if (busy
		|| !Features::Get().autoUpdate.current()
		|| AyraSettings::getInstance().reduceNetworkActivity()
		|| (_checked <= now && now - _checked < kCheckEach)) {
		return;
	}
	check(nullptr);
}

void Manager::check(base::weak_ptr<Window::Controller> window) {
	const auto byHand = (window != nullptr);
	setStage(Stage::Checking);
	const auto url = TestServer().isEmpty()
		? kApi.utf16()
		: (TestServer() + u"latest"_q);
	auto request = Request(url);
	request.setRawHeader("Accept", "application/vnd.github+json");
	const auto reply = _network.get(request);
	_reply = reply;
	connect(reply, &QNetworkReply::finished, this, [=] {
		reply->deleteLater();
		if (reply->error() != QNetworkReply::NoError) {
			LOG(("Update Error: %1").arg(reply->errorString()));
			setStage(Stage::Failed);
			if (const auto strong = window.get(); byHand && strong) {
				strong->showToast(u"AyraGram can't reach GitHub now. Try"
					" again later."_q);
			}
			return;
		}
		checked(reply->read(kAnswerLimit), window);
	});
}

void Manager::checked(
		const QByteArray &bytes,
		base::weak_ptr<Window::Controller> window) {
	const auto release = ParseRelease(bytes);
	if (!release) {
		setStage(Stage::Failed);
		if (const auto strong = window.get()) {
			strong->showToast(u"GitHub gave no clear answer. Try again"
				" later."_q);
		}
		return;
	}
	_checked = base::unixtime::now();
	saveMemory();
	if (release->number <= AppVersion || release->url.isEmpty()) {
		setStage(Stage::Latest);
		if (const auto strong = window.get()) {
			strong->showToast(u"Your version is up to date."_q);
		}
		return;
	}
	_release = *release;
	setStage(Stage::Found);
	if (const auto strong = window.get()) {
		showFound(strong);
	} else {
		showFoundByTimer();
	}
}

void Manager::showFoundByTimer() {
	const auto now = base::unixtime::now();
	if (_shown <= now && now - _shown < kShowEach) {
		return;
	}
	const auto window = Core::App().activePrimaryWindow();
	if (window
		&& window->sessionController()
		&& window->widget()->isActiveWindow()
		&& !Core::App().passcodeLocked()) {
		showFound(window);
	}
}

void Manager::showFound(not_null<Window::Controller*> window) {
	_shown = base::unixtime::now();
	saveMemory();

	auto text = u"AyraGram %1 is here. You have %2."_q.arg(
		_release.version,
		QString::fromLatin1(AppVersionStr));
	if (!_release.notes.isEmpty()) {
		text += u"\n\nWhat's new:\n"_q;
		for (const auto &note : _release.notes) {
			text += QChar(0x2022) + u" "_q + note + '\n';
		}
	}
	text = text.trimmed()
		+ u"\n\nYour chats, login and settings stay."_q;
	const auto weak = base::make_weak(window);
	window->show(Ui::MakeConfirmBox({
		.text = text,
		.confirmed = crl::guard(this, [=](Fn<void()> close) {
			close();
			if (_status.current().stage == Stage::Found) {
				load(weak);
			}
		}),
		.confirmText = rpl::single((_release.size > 0)
			? u"Update (%1 MB)"_q.arg((_release.size + 500000) / 1000000)
			: u"Update"_q),
		.cancelText = rpl::single(u"Later"_q),
	}));
}

void Manager::load(base::weak_ptr<Window::Controller> window) {
	QDir(Folder()).removeRecursively();
	const auto file = std::make_shared<QFile>(Folder() + u"update.zip"_q);
	if (!QDir().mkpath(Folder()) || !file->open(QIODevice::WriteOnly)) {
		failed(window, u"AyraGram can't write to its own folder."_q);
		return;
	}
	setStage(Stage::Loading);
	const auto reply = _network.get(Request(_release.url));
	const auto size = _release.size;
	const auto broken = std::make_shared<bool>(false);
	_reply = reply;
	connect(reply, &QNetworkReply::readyRead, this, [=] {
		const auto bytes = reply->readAll();
		if (file->write(bytes) != bytes.size() || file->size() > kZipLimit) {
			*broken = true;
			reply->abort();
			return;
		}
		if (size > 0) {
			setStage(
				Stage::Loading,
				int(std::clamp(file->size() * 100 / size, int64(0), int64(99))));
		}
	});
	connect(reply, &QNetworkReply::finished, this, [=] {
		reply->deleteLater();
		const auto rest = (reply->error() == QNetworkReply::NoError)
			? reply->readAll()
			: QByteArray();
		if (file->write(rest) != rest.size() || !file->flush()) {
			*broken = true;
		}
		file->close();
		if (*broken) {
			failed(window, u"There is not enough space for the update."_q);
		} else if (reply->error() == QNetworkReply::OperationCanceledError
			&& _status.current().stage != Stage::Loading) {
			QDir(Folder()).removeRecursively(); // Stopped by the user.
		} else if (reply->error() != QNetworkReply::NoError) {
			LOG(("Update Error: %1").arg(reply->errorString()));
			failed(window, u"The download stopped. Check your internet"
				" connection."_q);
		} else {
			prepare(window);
		}
	});
}

void Manager::prepare(base::weak_ptr<Window::Controller> window) {
	setStage(Stage::Preparing);
	const auto release = _release;
	const auto weak = QPointer<QObject>(this);
	crl::async([=] {
		auto files = Prepare(release);
		QFile::remove(Folder() + u"update.zip"_q);
		crl::on_main([=, files = std::move(files)] {
			if (!weak) {
				return;
			} else if (files.isEmpty()) {
				failed(window, u"The update file is damaged, so it was not"
					" installed."_q);
				return;
			}
			PendingUpdate() = { .version = release.version, .files = files };
			setStage(Stage::Ready);
			const auto strong = window.get();
			if (strong && !Core::App().passcodeLocked()) {
				showReady(strong);
			}
		});
	});
}

void Manager::showReady(not_null<Window::Controller*> window) {
	window->show(Ui::MakeConfirmBox({
		.text = u"AyraGram %1 is ready. It restarts to finish the"
			" update."_q.arg(_release.version),
		.confirmed = [=](Fn<void()> close) {
			close();
			PendingUpdate().agreed = true;
			cSetRestarting(true);
			Core::Quit();
		},
		.confirmText = rpl::single(u"Restart now"_q),
		.cancelText = rpl::single(u"Later"_q),
	}));
}

void Manager::stop() {
	if (_status.current().stage != Stage::Loading) {
		return;
	}
	setStage(Stage::Found);
	if (_reply) {
		_reply->abort();
	}
}

void Manager::failed(
		base::weak_ptr<Window::Controller> window,
		const QString &text) {
	QDir(Folder()).removeRecursively();
	setStage(Stage::Found);
	if (const auto strong = window.get()) {
		strong->show(Ui::MakeConfirmBox({
			.text = text + u" You can try again, or get the new version from"
				" GitHub."_q,
			.confirmed = [](Fn<void()> close) {
				close();
				File::OpenUrl(kPage.utf16());
			},
			.confirmText = rpl::single(u"Open GitHub"_q),
		}));
	}
}

void Manager::act(not_null<Window::Controller*> window) {
	switch (_status.current().stage) {
	case Stage::Idle:
	case Stage::Latest:
	case Stage::Failed: check(base::make_weak(window)); break;
	case Stage::Found: showFound(window); break;
	case Stage::Loading:
		window->show(Ui::MakeConfirmBox({
			.text = u"Stop the download?"_q,
			.confirmed = crl::guard(this, [=](Fn<void()> close) {
				close();
				stop();
			}),
			.confirmText = rpl::single(u"Stop"_q),
		}));
		break;
	case Stage::Ready: showReady(window); break;
	case Stage::Checking:
	case Stage::Preparing: break;
	}
}

void Manager::setStage(Stage stage, int percent) {
	const auto known = (stage != Stage::Idle)
		&& (stage != Stage::Checking)
		&& (stage != Stage::Latest)
		&& (stage != Stage::Failed);
	_status = Status{
		.stage = stage,
		.version = known ? _release.version : QString(),
		.percent = percent,
	};
}

void Manager::readMemory() {
	auto file = QFile(MemoryPath());
	if (file.open(QIODevice::ReadOnly)) {
		const auto data = QJsonDocument::fromJson(file.readAll()).object();
		_checked = data[u"checked"_q].toInt();
		_shown = data[u"shown"_q].toInt();
	}
}

void Manager::saveMemory() {
	auto file = QSaveFile(MemoryPath());
	if (file.open(QIODevice::WriteOnly)) {
		file.write(QJsonDocument(QJsonObject{
			{ u"checked"_q, _checked },
			{ u"shown"_q, _shown },
		}).toJson());
		file.commit();
	}
}

QPointer<Manager> Instance;

[[nodiscard]] QString Target(const QString &path) {
	// Someone may have given the exe another name.
	return cExeDir() + ((path == kExe.utf16()) ? cExeName() : path);
}

void SaveVersionForWindows(const QString &version) {
#ifdef Q_OS_WIN
	// The version that "Installed apps" shows, if setup installed this copy.
	auto settings = QSettings(
		u"HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion"
			"\\Uninstall\\"_q + AppId.utf16() + u"_is1"_q,
		QSettings::NativeFormat);
	const auto location = settings.value(u"InstallLocation"_q).toString();
	if (!location.isEmpty() && QDir(location) == QDir(cExeDir())) {
		settings.setValue(u"DisplayVersion"_q, version);
	}
#endif // Q_OS_WIN
}

} // namespace

bool Supported() {
#if defined Q_OS_WIN && defined Q_PROCESSOR_X86_64
	return true;
#else // Q_OS_WIN && Q_PROCESSOR_X86_64
	return false;
#endif // Q_OS_WIN && Q_PROCESSOR_X86_64
}

rpl::producer<Status> StatusValue() {
	return Instance ? Instance->value() : rpl::single(Status());
}

QString BarText(const Status &status) {
	switch (status.stage) {
	case Stage::Found: return u"Update to %1"_q.arg(status.version);
	case Stage::Loading:
		return u"Downloading the update: %1%"_q.arg(status.percent);
	case Stage::Preparing: return u"Checking the update"_q;
	case Stage::Ready: return u"Restart to update"_q;
	default: return QString();
	}
}

QString SettingsText(const Status &status) {
	switch (status.stage) {
	case Stage::Checking: return u"Checking"_q;
	case Stage::Latest: return u"Up to date"_q;
	case Stage::Failed: return u"Could not check"_q;
	case Stage::Found: return u"%1 is here"_q.arg(status.version);
	case Stage::Loading: return u"%1%"_q.arg(status.percent);
	case Stage::Preparing: return u"Checking the file"_q;
	case Stage::Ready: return u"Restart to update"_q;
	default: return QString::fromLatin1(AppVersionStr);
	}
}

void Start() {
	if (!Supported() || Instance) {
		return;
	}
	Instance = new Manager(QCoreApplication::instance());
}

void Act(not_null<Window::Controller*> window) {
	if (Instance) {
		Instance->act(window);
	}
}

void ApplyOnExit() {
	const auto &pending = PendingUpdate();
	if (!pending.agreed || pending.files.isEmpty()) {
		return;
	}
	const auto fresh = Folder() + u"new/"_q;
	const auto old = Folder() + u"old/"_q;
	struct Step {
		QString target;
		QString kept; // Empty if there was no such file before.
	};
	auto done = std::vector<Step>();
	const auto undo = [&] {
		for (auto i = done.rbegin(); i != done.rend(); ++i) {
			QFile::remove(i->target);
			if (!i->kept.isEmpty()) {
				QFile::rename(i->kept, i->target);
			}
		}
	};
	for (const auto &path : pending.files) {
		const auto target = Target(path);
		auto kept = QString();
		QDir().mkpath(QFileInfo(target).absolutePath());
		if (QFile::exists(target)) {
			// An open program can't be replaced, but it can be moved.
			kept = old + path;
			QDir().mkpath(QFileInfo(kept).absolutePath());
			if (!QFile::rename(target, kept)) {
				LOG(("Update Error: could not move %1.").arg(path));
				undo();
				return;
			}
		}
		done.push_back({ target, kept });
		if (!QFile::rename(fresh + path, target)) {
			LOG(("Update Error: could not replace %1.").arg(path));
			undo();
			return;
		}
	}
	SaveVersionForWindows(pending.version);
	LOG(("Update Info: %1 is in place.").arg(pending.version));
}

} // namespace Ayra::Updater
