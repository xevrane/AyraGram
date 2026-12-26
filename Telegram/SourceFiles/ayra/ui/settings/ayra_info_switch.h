// This file is part of AyraGram Desktop.
//
// A settings row with a short explanation right under its name.
#pragma once

#include "settings/settings_builder.h"

namespace Ui {
class RpWidget;
class VerticalLayout;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace Settings::AyraBuilder {

struct InfoSwitchArgs {
	QString id;
	QString title;
	QString about;
	rpl::producer<bool> checked;
	Fn<void(bool)> change; // The row itself only follows "checked".
	bool radio = false;

	// The small lock near the switch, if there is one.
	rpl::producer<bool> locked;
	Fn<void(bool)> lock;

	QStringList keywords;
};

not_null<Ui::RpWidget*> AddInfoSwitch(
	not_null<Ui::VerticalLayout*> container,
	InfoSwitchArgs &&args);
void AddInfoSwitch(
	Builder::SectionBuilder &builder,
	InfoSwitchArgs &&args);

// For a switch from Ayra::Features.
void AddFeatureSwitch(
	Builder::SectionBuilder &builder,
	const QString &id,
	const QString &title,
	const QString &about,
	rpl::variable<bool> &field,
	QStringList keywords = {});

// Two rows, "From" and "Until", in minutes from midnight.
void AddHours(
	not_null<Ui::VerticalLayout*> container,
	not_null<Window::SessionController*> controller,
	rpl::producer<bool> shown,
	Fn<int()> from,
	Fn<int()> till,
	Fn<void(int from, int till)> change);

} // namespace Settings::AyraBuilder
