// This file is part of AyraGram Desktop.
//
// Our settings in one file, to move them to another computer. It has no
// messages, accounts, PIN codes or lists of what was read.
#pragma once

namespace Window {
class SessionController;
} // namespace Window

namespace Ayra::Backup {

void SaveToFile(not_null<Window::SessionController*> controller);
void LoadFromFile(not_null<Window::SessionController*> controller);

} // namespace Ayra::Backup
