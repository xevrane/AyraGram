// AyraGram: go to any chat, setting or action from the keyboard.
#pragma once

namespace Window {
class SessionController;
} // namespace Window

namespace Ayra::QuickJump {

void Attach(not_null<Window::SessionController*> controller);
void Show(not_null<Window::SessionController*> controller);

} // namespace Ayra::QuickJump
