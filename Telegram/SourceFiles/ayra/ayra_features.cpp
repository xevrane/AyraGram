// This file is part of AyraGram Desktop.
#include "ayra/ayra_features.h"

#include "settings.h"
#include "ui/effects/animation_value.h"
#include "styles/style_dialogs.h"

#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QSaveFile>

namespace Ayra::Features {
namespace {

[[nodiscard]] QString Path() {
	return cWorkingDir() + u"tdata/ayra_features.json"_q;
}

[[nodiscard]] float64 MotionScale(int motion) {
	constexpr float64 kScales[] = { 1.6, 1.25, 1., .75, .5 };
	return kScales[std::clamp(motion, 0, kMotionCount - 1)];
}

template <typename Callback>
void Enumerate(Data &data, Callback &&callback) {
	callback(u"quickJump"_q, data.quickJump);
	callback(u"catchUp"_q, data.catchUp);
	callback(u"waiting"_q, data.waiting);
	callback(u"snooze"_q, data.snooze);
	callback(u"slideAnswer"_q, data.slideAnswer);
	callback(u"cat"_q, data.cat);
	callback(u"messageButtons"_q, data.messageButtons);
	callback(u"ghostButton"_q, data.ghostButton);
	callback(u"ghostWarning"_q, data.ghostWarning);
	callback(u"glow"_q, data.glow);
	callback(u"motion"_q, data.motion);
	callback(u"compactList"_q, data.compactList);
	callback(u"icon"_q, data.icon);
	callback(u"quietHours"_q, data.quietHours);
	callback(u"quietFrom"_q, data.quietFrom);
	callback(u"quietTill"_q, data.quietTill);
	callback(u"autoUpdate"_q, data.autoUpdate);
	callback(u"localFolderTags"_q, data.localFolderTags);
}

void Read(const QJsonValue &from, rpl::variable<bool> &to) {
	if (from.isBool()) {
		to = from.toBool();
	}
}

void Read(const QJsonValue &from, rpl::variable<int> &to) {
	if (from.isDouble()) {
		to = from.toInt(to.current());
	}
}

void Read(const QJsonValue &from, rpl::variable<QString> &to) {
	if (from.isString()) {
		to = from.toString();
	}
}

void Fill(Data &data, const QJsonObject &from) {
	Enumerate(data, [&](const QString &name, auto &field) {
		Read(from[name], field);
	});
	data.glow = std::clamp(data.glow.current(), 0, kGlowMax);
	data.motion = std::clamp(data.motion.current(), 0, kMotionCount - 1);
	for (const auto field : { &data.quietFrom, &data.quietTill }) {
		*field = std::clamp(field->current(), 0, kDayMinutes - 1);
	}
	if (!ranges::contains(Icons(), data.icon.current())) {
		data.icon = Icons().front();
	}
}

} // namespace

Data &Get() {
	static const auto result = [] {
		// Not destroyed, it can be used while quitting.
		const auto data = new Data();
		auto file = QFile(Path());
		if (file.open(QIODevice::ReadOnly)) {
			Fill(*data, QJsonDocument::fromJson(file.readAll()).object());
		}
		static auto lifetime = rpl::lifetime();
		data->motion.value() | rpl::on_next([](int motion) {
			anim::SetDurationScale(MotionScale(motion));
		}, lifetime);
		return data;
	}();
	return *result;
}

QJsonObject ToJson() {
	auto result = QJsonObject();
	Enumerate(Get(), [&](const QString &name, auto &field) {
		result.insert(name, field.current());
	});
	return result;
}

void FromJson(const QJsonObject &data) {
	Fill(Get(), data);
	Save();
}

void Save() {
	auto file = QSaveFile(Path());
	if (!file.open(QIODevice::WriteOnly)
		|| file.write(QJsonDocument(ToJson()).toJson()) < 0
		|| !file.commit()) {
		LOG(("Features Error: could not save the switches."));
	}
}

const std::vector<QString> &Icons() {
	static const auto result = std::vector<QString>{
		u"default"_q,
		u"dark"_q,
		u"light"_q,
		u"deep"_q,
		u"outline"_q,
		u"sleepy"_q,
	};
	return result;
}

float64 Glow() {
	return Get().glow.current() / 100.;
}

QString MotionName(int motion) {
	switch (motion) {
	case 0: return u"Slowest"_q;
	case 1: return u"Slow"_q;
	case 3: return u"Fast"_q;
	case 4: return u"Fastest"_q;
	}
	return u"Normal"_q;
}

void ApplyRowStyles() {
	if (!Get().compactList.current()) {
		return;
	}
	// The values are only references for everyone else. They are filled by
	// style::StartManager() and nobody has used them yet.
	const auto change = [](const auto &value, auto now) {
		const_cast<std::decay_t<decltype(value)>&>(value) = now;
	};
	const auto s = [](int value) { return style::ConvertScale(value); };
	const auto smaller = [&](
			const style::DialogRow &row,
			int height,
			int photoTop,
			int nameTop,
			int textTop) {
		const auto left = row.padding.left();
		auto now = row;
		now.height = s(height);
		now.padding = QMargins(
			left,
			s(photoTop),
			row.padding.right(),
			s(photoTop));
		now.photoSize = s(38);
		now.nameLeft = now.textLeft = left + s(38) + s(12);
		now.nameTop = s(nameTop);
		now.textTop = s(textTop);
		if (row.tagTop) {
			now.tagTop = s(46);
		}
		change(row, now);
	};
	for (const auto row : {
			&st::defaultDialogRow,
			&st::forumDialogRow,
			&st::communityInfoDialogRow,
			&st::communityInfoForumDialogRow }) {
		smaller(*row, 54, 8, 8, 28);
	}
	for (const auto row : {
			&st::taggedDialogRow,
			&st::taggedForumDialogRow,
			&st::communityInfoTaggedDialogRow,
			&st::communityInfoTaggedForumDialogRow }) {
		smaller(*row, 70, 16, 6, 25);
	}
	change(st::dialogsRowHeight, s(54));
}

bool NowBetween(int from, int till) {
	const auto time = QTime::currentTime();
	const auto now = time.hour() * 60 + time.minute();
	return (from < till)
		? (now >= from && now < till)
		: (from > till)
		? (now >= from || now < till)
		: false;
}

bool QuietNow() {
	const auto &data = Get();
	return data.quietHours.current()
		&& NowBetween(data.quietFrom.current(), data.quietTill.current());
}

QString MinutesText(int minutes) {
	return QLocale().toString(
		QTime(minutes / 60, minutes % 60),
		QLocale::ShortFormat);
}

} // namespace Ayra::Features
