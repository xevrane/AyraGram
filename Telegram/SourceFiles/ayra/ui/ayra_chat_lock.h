// AyraGram: a PIN on separate chats.
#pragma once

class PeerData;
class QPainter;

namespace Window {
class SessionController;
class SectionMemento;
} // namespace Window

namespace Ayra::ChatLock {

// This only hides the chats in the app, the files on disk stay the same.

[[nodiscard]] bool Locked(not_null<const PeerData*> peer);

// Locked and the PIN was not entered yet.
[[nodiscard]] bool Hidden(not_null<const PeerData*> peer);
[[nodiscard]] QString HiddenName();
[[nodiscard]] QString HiddenText();

// Changes each time some chat becomes hidden or shown.
[[nodiscard]] int Version();

void Attach(not_null<Window::SessionController*> controller);

// Returns true if the PIN should be entered first, asks for it then.
bool Ask(
	not_null<Window::SessionController*> controller,
	PeerData *peer,
	Fn<void()> done);
[[nodiscard]] PeerData *PeerOf(Window::SectionMemento *memento);

void Lock(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer);
void RemoveLock(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer);
void HideNow(not_null<PeerData*> peer);
// Some chat was closed, so it may need to hide again.
void CheckLeft();
void AccountLoggedOut(uint64 selfId);

[[nodiscard]] rpl::producer<QString> SettingsLabel();
void ShowSettings(not_null<Window::SessionController*> controller);

void PaintUserpic(QPainter &p, int x, int y, int size);

} // namespace Ayra::ChatLock
