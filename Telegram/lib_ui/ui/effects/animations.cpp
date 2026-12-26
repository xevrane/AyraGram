// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/effects/animations.h"

#include "base/invoke_queued.h"
#include "ui/ui_utility.h"
#include "styles/style_basic.h"

#include <QtCore/QPointer>

#include <crl/crl_on_main.h>
#include <crl/crl.h>
#include <rpl/filter.h>
#include <range/v3/algorithm/remove_if.hpp>
#include <range/v3/algorithm/remove.hpp>
#include <range/v3/algorithm/find.hpp>

#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>
#include <condition_variable>
#include <mutex>
#include <thread>
#endif // Q_OS_WIN

namespace Ui {
namespace Animations {
namespace {

constexpr auto kAnimationTick = crl::time(1000) / st::universalDuration;
constexpr auto kIgnoreUpdatesTimeout = crl::time(4);
constexpr auto kClockFallback = crl::time(50);

Manager *ManagerInstance = nullptr;
bool ScheduleWithInvokeQueued = false;

} // namespace

#ifdef Q_OS_WIN

// AyraGram: one tick right after each refresh of the screen, so that each
// refresh shows exactly one new state. On a slow computer the ticks do not
// pile up, because the next one is requested only after an update.
class ScreenClock final {
public:
	explicit ScreenClock(Fn<void()> tick);
	~ScreenClock();

	void request();

private:
	void run();

	const Fn<void()> _tick;
	std::mutex _mutex;
	std::condition_variable _condition;
	bool _requested = false;
	bool _quit = false;
	std::thread _thread;

};

ScreenClock::ScreenClock(Fn<void()> tick)
: _tick(std::move(tick))
, _thread([=] { run(); }) {
}

ScreenClock::~ScreenClock() {
	{
		const auto lock = std::unique_lock(_mutex);
		_quit = true;
	}
	_condition.notify_one();
	_thread.join();
}

void ScreenClock::request() {
	{
		const auto lock = std::unique_lock(_mutex);
		_requested = true;
	}
	_condition.notify_one();
}

void ScreenClock::run() {
	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
	auto last = crl::profile_time();
	while (true) {
		{
			auto lock = std::unique_lock(_mutex);
			_condition.wait(lock, [&] { return _requested || _quit; });
			if (_quit) {
				return;
			}
			_requested = false;
		}
		// Without a working compositor don't spin, use the usual tick.
		const auto failed = FAILED(DwmFlush());
		const auto now = crl::profile();
		if (failed || (now - last < 1000)) {
			Sleep(DWORD(kAnimationTick));
		}
		last = crl::profile();
		_tick();
	}
}

#else // Q_OS_WIN

class ScreenClock final {
};

#endif // Q_OS_WIN

void Basic::start() {
	Expects(ManagerInstance != nullptr);

	if (animating()) {
		restart();
	} else {
		ManagerInstance->start(this);
	}
}

void Basic::stop() {
	Expects(ManagerInstance != nullptr);

	if (animating()) {
		ManagerInstance->stop(this);
	}
}

void Basic::restart() {
	Expects(_started >= 0);

	_started = crl::now();

	Ensures(_started >= 0);
}

void Basic::markStarted() {
	Expects(_started < 0);

	_started = crl::now();

	Ensures(_started >= 0);
}

void Basic::markStopped() {
	Expects(_started >= 0);

	_started = -1;
}

Manager::Manager() {
	Expects(ManagerInstance == nullptr);

	ManagerInstance = this;

	crl::on_main_update_requests(
	) | rpl::filter([=] {
		return (_lastUpdateTime + kIgnoreUpdatesTimeout < crl::now());
	}) | rpl::on_next([=] {
		update();
	}, _lifetime);
}

Manager::~Manager() {
	Expects(ManagerInstance == this);
	Expects(_active.empty());
	Expects(_starting.empty());

	_clock = nullptr;
	ManagerInstance = nullptr;
}

void Manager::start(not_null<Basic*> animation) {
	_forceImmediateUpdate = true;
	if (_updating) {
		_starting.emplace_back(animation.get());
	} else {
		schedule();
		_active.emplace_back(animation.get());
	}
}

void Manager::stop(not_null<Basic*> animation) {
	if (empty(_active) && empty(_starting)) {
		return;
	}
	const auto value = animation.get();
	const auto proj = &ActiveBasicPointer::get;
	auto &list = _updating ? _starting : _active;
	list.erase(ranges::remove(list, value, proj), end(list));

	if (_updating) {
		const auto i = ranges::find(_active, value, proj);
		if (i != end(_active)) {
			*i = nullptr;
			_removedWhileUpdating = true;
		}
	} else if (empty(_active)) {
		stopTimer();
	}
}

void Manager::update() {
	if (_active.empty() || _updating || _scheduled) {
		return;
	}
	const auto now = crl::now();
	if (_forceImmediateUpdate) {
		_forceImmediateUpdate = false;
	}
	schedule();

	_updating = true;
	const auto guard = gsl::finally([&] { _updating = false; });

	_lastUpdateTime = now;
	const auto isFinished = [&](const ActiveBasicPointer &element) {
		return !element.call(now);
	};
	_active.erase(ranges::remove_if(_active, isFinished), end(_active));

	if (_removedWhileUpdating) {
		_removedWhileUpdating = false;
		const auto proj = &ActiveBasicPointer::get;
		_active.erase(ranges::remove(_active, nullptr, proj), end(_active));
	}

	if (!empty(_starting)) {
		_active.insert(
			end(_active),
			std::make_move_iterator(begin(_starting)),
			std::make_move_iterator(end(_starting)));
		_starting.clear();
	}
}

void Manager::updateQueued() {
	Expects(_timerId == 0);

	_timerId = -1;
	InvokeQueued(delayedCallGuard(), [=] {
		Expects(_timerId < 0);

		_timerId = 0;
		update();
	});
}

void Manager::schedule() {
	if (_scheduled || _timerId < 0) {
		return;
	}
	stopTimer();

	_scheduled = true;
	const auto callback = [=] {
		_scheduled = false;
		if (_active.empty()) {
			return;
		}
		if (_forceImmediateUpdate) {
			_forceImmediateUpdate = false;
			updateQueued();
		} else {
#ifdef Q_OS_WIN
			if (!_clock) {
				_clock = std::make_unique<ScreenClock>([=] {
					QMetaObject::invokeMethod(this, [=] {
						if (_timerId > 0) {
							update();
						}
					}, Qt::QueuedConnection);
				});
			}
			_timerId = startTimer(kClockFallback, Qt::PreciseTimer);
			_clock->request();
			return;
#endif // Q_OS_WIN
			const auto next = _lastUpdateTime + kAnimationTick;
			const auto now = crl::now();
			if (now < next) {
				_timerId = startTimer(next - now, Qt::PreciseTimer);
			} else {
				updateQueued();
			}
		}
	};
	if (!ScheduleWithInvokeQueued) [[likely]] {
		PostponeCall(delayedCallGuard(), callback);
	} else {
		InvokeQueued(delayedCallGuard(), callback);
	}
}

not_null<const QObject*> Manager::delayedCallGuard() const {
	return static_cast<const QObject*>(this);
}

void Manager::stopTimer() {
	if (_timerId > 0) {
		killTimer(base::take(_timerId));
	}
}

void Manager::timerEvent(QTimerEvent *e) {
	update();
}

void Manager::SetScheduleWithInvokeQueued(bool value) {
	ScheduleWithInvokeQueued = value;
}

} // namespace Animations
} // namespace Ui
