// AyraGram: saved messages sorted by what they are.
#pragma once

#include "ayra/ui/ayra_chat_bar.h"
#include "ayra/ui/ayra_message_kind.h"

namespace Ayra::Saved {

[[nodiscard]] base::unique_qptr<ChatBar> MakeBar(
	not_null<QWidget*> bars,
	not_null<QWidget*> page,
	not_null<Window::SessionController*> controller,
	not_null<History*> history,
	Fn<void()> restack,
	Fn<void()> focus);

void Open(
	not_null<Window::SessionController*> controller,
	MessageKind kind);

} // namespace Ayra::Saved
