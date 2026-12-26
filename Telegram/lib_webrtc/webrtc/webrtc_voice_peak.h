// AyraGram: how loud the microphone and the speakers are right now.
#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>

namespace Webrtc {

class VoicePeak final {
public:
	void add(const void *data, int samples) {
		const auto from = static_cast<const int16_t*>(data);
		auto peak = 0;
		for (auto i = 0; i != samples; ++i) {
			const auto value = int(from[i]);
			peak = std::max(peak, value < 0 ? -value : value);
		}
		auto was = _peak.load(std::memory_order_relaxed);
		while (was < peak
			&& !_peak.compare_exchange_weak(
				was,
				peak,
				std::memory_order_relaxed)) {
		}
	}

	// Loudest sample since the last call, from 0 to 1.
	[[nodiscard]] double take() {
		return _peak.exchange(0, std::memory_order_relaxed) / 32768.;
	}

private:
	std::atomic<int> _peak = 0;

};

inline VoicePeak MicrophonePeak;
inline VoicePeak SpeakersPeak;

} // namespace Webrtc
