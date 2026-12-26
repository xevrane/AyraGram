// AyraGram: snoozed chats and the list of people who wait for a reply.
#pragma once

class History;
class PeerData;

namespace Main {
class Session;
} // namespace Main

namespace style {
struct SideBarButton;
} // namespace style

namespace Ui {
class RpWidget;
class VerticalLayout;
} // namespace Ui

namespace Ui::Menu {
struct MenuCallback;
} // namespace Ui::Menu

namespace Window {
class SessionController;
} // namespace Window

namespace Ayra::Later {

// Both lists are kept on this computer only.

void Attach(not_null<Window::SessionController*> controller);

[[nodiscard]] bool Snoozed(not_null<const PeerData*> peer);

// When the chat came back, it stays on top until something newer.
[[nodiscard]] TimeId BackAt(not_null<const PeerData*> peer);

void Snooze(
	not_null<Window::SessionController*> controller,
	not_null<History*> history,
	TimeId till);
void FillSnoozeMenu(
	not_null<Window::SessionController*> controller,
	not_null<History*> history,
	const Ui::Menu::MenuCallback &addAction);

[[nodiscard]] rpl::producer<int> SnoozedCount(
	not_null<Main::Session*> session);
[[nodiscard]] rpl::producer<int> WaitingCount(
	not_null<Main::Session*> session);

void ShowSnoozed(not_null<Window::SessionController*> controller);
void ShowWaiting(not_null<Window::SessionController*> controller);

[[nodiscard]] object_ptr<Ui::VerticalLayout> MakeRailButtons(
	not_null<Ui::RpWidget*> parent,
	not_null<Window::SessionController*> controller,
	const style::SideBarButton &st,
	bool showIcon,
	bool showText);

} // namespace Ayra::Later
