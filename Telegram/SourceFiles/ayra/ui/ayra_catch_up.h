// AyraGram: what happened in a chat while you were away.
#pragma once

#include "ayra/ui/ayra_chat_bar.h"

namespace Ayra::CatchUp {

[[nodiscard]] bool Needed(not_null<History*> history);
[[nodiscard]] base::unique_qptr<ChatBar> MakeBar(
	not_null<QWidget*> bars,
	not_null<Window::SessionController*> controller,
	not_null<History*> history);

void Show(
	not_null<Window::SessionController*> controller,
	not_null<History*> history);

} // namespace Ayra::CatchUp
