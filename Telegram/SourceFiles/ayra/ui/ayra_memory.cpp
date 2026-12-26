// This is the source code of AyraGram for Desktop.
#include "ayra/ui/ayra_memory.h"

#include "base/timer.h"

#include <QtGui/QGuiApplication>

#ifdef Q_OS_WIN
#include <windows.h>
#endif // Q_OS_WIN

namespace Ayra {
namespace {

constexpr auto kIdleDelay = 30 * crl::time(1000);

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

} // namespace

void StartMemoryCare() {
	static auto Timer = base::Timer([] { ReturnUnused(); });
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
