// AyraGram: one more bar above the messages of a chat.
#pragma once

#include "base/unique_qptr.h"
#include "ui/rp_widget.h"

class History;

namespace Window {
class SessionController;
} // namespace Window

namespace Ayra {

class ChatBar : public Ui::RpWidget {
public:
	using RpWidget::RpWidget;

	// Places of the name of the chat and of the messages.
	virtual void setAreas(QRect header, QRect messages) {
	}
	// The parent hides all its children for the opening animation.
	virtual void restore() {
	}
	// The lists cover the messages and the small bars above them.
	virtual void raisePage() {
	}
	// The search field covers the name of the chat.
	virtual void raiseSearch() {
	}
	virtual void showChat() {
	}
	virtual bool showSearch() {
		return false;
	}
	virtual bool escape() {
		return false;
	}
};

// Returns nullptr if the chat needs no bar.
[[nodiscard]] base::unique_qptr<ChatBar> MakeChatBar(
	not_null<QWidget*> bars,
	not_null<QWidget*> page,
	not_null<Window::SessionController*> controller,
	not_null<History*> history,
	Fn<void()> restack,
	Fn<void()> focus);

} // namespace Ayra
