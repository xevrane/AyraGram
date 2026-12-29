// This file is part of AyraGram Desktop.
//
// The switches of our own features. They live in their own file, so that
// a change here does not rebuild everything that uses AyraSettings.
#pragma once

#include "rpl/variable.h"

#include <QtCore/QJsonObject>

namespace Ayra::Features {

constexpr auto kGlowStep = 25;
constexpr auto kGlowMax = 150;
constexpr auto kMotionNormal = 2;
constexpr auto kMotionCount = 5;
constexpr auto kDayMinutes = 24 * 60;

struct Data {
	rpl::variable<bool> quickJump = true;
	rpl::variable<bool> catchUp = true;
	rpl::variable<bool> waiting = true;
	rpl::variable<bool> snooze = true;
	rpl::variable<bool> slideAnswer = true;
	rpl::variable<bool> cat = true;
	rpl::variable<bool> messageButtons = true;
	rpl::variable<bool> ghostButton = true;
	rpl::variable<bool> ghostWarning = true;

	rpl::variable<int> glow = 100; // Percent.
	rpl::variable<int> motion = kMotionNormal; // From slow to fast.
	rpl::variable<bool> compactList = false; // After a restart.
	rpl::variable<QString> icon = u"default"_q;

	rpl::variable<bool> quietHours = false;
	rpl::variable<int> quietFrom = 22 * 60; // Minutes from midnight.
	rpl::variable<int> quietTill = 7 * 60;

	rpl::variable<bool> autoUpdate = true;

	rpl::variable<bool> localFolderTags = false; // With Local Premium.
};

[[nodiscard]] Data &Get();
void Save();

template <typename Type>
void Set(rpl::variable<Type> &field, Type value) {
	if (field.current() != value) {
		field = value;
		Save();
	}
}

[[nodiscard]] QJsonObject ToJson();
void FromJson(const QJsonObject &data);

[[nodiscard]] const std::vector<QString> &Icons();

// From 0. to 1.5, where 1. is the usual look.
[[nodiscard]] float64 Glow();
[[nodiscard]] QString MotionName(int motion);

// Changes the sizes of the chat rows, before any of them is created.
void ApplyRowStyles();

[[nodiscard]] bool NowBetween(int from, int till);
[[nodiscard]] bool QuietNow();
[[nodiscard]] QString MinutesText(int minutes);

} // namespace Ayra::Features
