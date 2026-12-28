// This file is part of AyraGram Desktop.
//
// Updates from the releases of AyraGram on GitHub. The app looks for a new
// version, loads the portable zip, checks our signature inside it and swaps
// its own files on the next restart. Nothing is loaded without a click.
#pragma once

#include "rpl/producer.h"

namespace Window {
class Controller;
} // namespace Window

namespace Ayra::Updater {

enum class Stage {
	Idle,
	Checking,
	Latest,
	Failed,
	Found,
	Loading,
	Preparing,
	Ready,
};

struct Status {
	Stage stage = Stage::Idle;
	QString version; // Of the new version, "7.5.3".
	int percent = 0;

	friend inline bool operator==(const Status&, const Status&) = default;
};

[[nodiscard]] bool Supported();
[[nodiscard]] rpl::producer<Status> StatusValue();

// For the bar below the chats. Empty when there is nothing to show.
[[nodiscard]] QString BarText(const Status &status);
[[nodiscard]] QString SettingsText(const Status &status);

void Start();

// The next step: check, show what is new, stop the download or restart.
void Act(not_null<Window::Controller*> window);

// Called when the app has finished. Swaps the files if the user agreed.
void ApplyOnExit();

} // namespace Ayra::Updater
