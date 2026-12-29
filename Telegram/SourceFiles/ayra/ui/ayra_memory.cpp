// This is the source code of AyraGram for Desktop.
#include "ayra/ui/ayra_memory.h"

#include "base/timer.h"
#include "base/weak_ptr.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/view/history_view_element.h"

#include <QtGui/QGuiApplication>

#ifdef Q_OS_WIN
#include <windows.h>
#endif // Q_OS_WIN

namespace Ayra {
namespace {

constexpr auto kIdleDelay = 30 * crl::time(1000);
constexpr auto kIdleRepeat = 5 * 60 * crl::time(1000);
constexpr auto kCheckChats = 60 * crl::time(1000);
constexpr auto kKeepChat = 30 * 60 * crl::time(1000);

// It was left in the middle, so its position is worth more.
constexpr auto kKeepScrolledChat = 3 * 60 * 60 * crl::time(1000);

struct LeftChat {
	base::weak_ptr<History> history;
	crl::time when = 0;
};

[[nodiscard]] base::flat_map<not_null<History*>, int> &ShownChats() {
	static auto Result = base::flat_map<not_null<History*>, int>();
	return Result;
}

[[nodiscard]] std::vector<LeftChat> &LeftChats() {
	static auto Result = std::vector<LeftChat>();
	return Result;
}

void ReturnUnused() {
#ifdef Q_OS_WIN
	crl::async([] {
		// Freed memory is kept in the heap caches until this call.
		auto info = HEAP_OPTIMIZE_RESOURCES_INFORMATION{
			.Version = HEAP_OPTIMIZE_RESOURCES_CURRENT_VERSION,
		};
		HeapSetInformation(
			nullptr,
			HeapOptimizeResources,
			&info,
			sizeof(info));
	});
#endif // Q_OS_WIN
}

// What the server can't send again has to stay.
[[nodiscard]] bool CanBeLoadedAgain(not_null<History*> history) {
	if (!history->clientSideMessages().empty()) {
		return false;
	}
	for (const auto &block : history->blocks) {
		for (const auto &view : block->messages) {
			if (view->data()->isDeleted()) {
				return false;
			}
		}
	}
	return true;
}

// Returns true if there is nothing more to wait for.
[[nodiscard]] bool Forget(const LeftChat &chat, crl::time now) {
	const auto history = chat.history.get();
	if (!history || history->isEmpty() || ShownChats().contains(history)) {
		return true;
	}
	const auto keep = history->scrollTopItem
		? kKeepScrolledChat
		: kKeepChat;
	if (now - chat.when < keep) {
		return false;
	}
	if (CanBeLoadedAgain(history)) {
		history->clear(History::ClearType::Unload);
	}
	return true;
}

void CheckLeftChats() {
	const auto now = crl::now();
	auto &list = LeftChats();
	list.erase(ranges::remove_if(list, [&](const LeftChat &chat) {
		return Forget(chat, now);
	}), end(list));
}

[[nodiscard]] base::Timer &ChatsTimer() {
	static auto Result = base::Timer([] {
		CheckLeftChats();
		if (LeftChats().empty()) {
			ChatsTimer().cancel();
		}
	});
	return Result;
}

} // namespace

void ChatShown(not_null<History*> history) {
	++ShownChats()[history];
}

void ChatHidden(not_null<History*> history) {
	auto &shown = ShownChats();
	const auto i = shown.find(history);
	if (i == end(shown)) {
		return;
	} else if (--i->second > 0) {
		return;
	}
	shown.erase(i);

	auto &list = LeftChats();
	const auto raw = history.get();
	list.erase(ranges::remove_if(list, [&](const LeftChat &chat) {
		return (chat.history.get() == raw);
	}), end(list));
	list.push_back({ base::make_weak(raw), crl::now() });
	if (!ChatsTimer().isActive()) {
		ChatsTimer().callEach(kCheckChats);
	}
}

void StartMemoryCare() {
	static base::Timer Timer([] {
		ReturnUnused();
		if (QGuiApplication::applicationState() != Qt::ApplicationActive) {
			// Messages keep coming while the app is in the background.
			Timer.callOnce(kIdleRepeat);
		}
	});
	QObject::connect(
		qGuiApp,
		&QGuiApplication::applicationStateChanged,
		qGuiApp,
		[](Qt::ApplicationState state) {
			if (state == Qt::ApplicationActive) {
				Timer.cancel();
			} else if (!Timer.isActive()) {
				Timer.callOnce(kIdleDelay);
			}
		});

	// Loading everything on launch leaves a lot of unused memory.
	Timer.callOnce(kIdleDelay);
}

} // namespace Ayra
