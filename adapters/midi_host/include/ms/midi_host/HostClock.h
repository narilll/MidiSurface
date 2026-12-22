#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ms::midi_host {

// One render block of host transport, as the AUv3 play head reports it.
struct HostTransport {
    bool playing = false;
    double ppqStart = 0.0;  // quarter notes at the first sample of the block
    double bpm = 0.0;
    double blockSeconds = 0.0;
};

// Turns host transport into MIDI realtime bytes (design §3): FA on a stopped→playing edge and on a
// jump while playing (loop, relocate), one F8 per 1/24 beat boundary in [ppqStart, ppqEnd), nothing
// while stopped. Pure arithmetic; render thread only.
class HostClock {
public:
    static constexpr std::uint8_t kStart = 0xFA;
    static constexpr std::uint8_t kClock = 0xF8;
    static constexpr int kMaxClocksPerBlock = 96;  // four beats; bounds the render thread

    // Calls emit(std::uint8_t status) for each byte, in order. emit must not allocate.
    // A block with a non-finite or non-positive bpm, blockSeconds or ppq emits nothing and leaves
    // the state alone.
    template <class Emit>
    void process(const HostTransport& t, Emit&& emit) noexcept {
        if (!t.playing) {
            playing_ = false;
            return;
        }
        const double ppqEnd = t.ppqStart + t.bpm / 60.0 * t.blockSeconds;
        if (!(t.bpm > 0.0 && t.blockSeconds > 0.0 && t.ppqStart >= 0.0 && std::isfinite(ppqEnd))) {
            return;  // NaN fails every comparison above; inf bpm or seconds makes ppqEnd non-finite
        }
        // Any discontinuity (loop, relocate either way) restarts TickSource's count.
        if (!playing_ || std::abs(t.ppqStart - lastPpqEnd_) > kTick) {
            emit(kStart);
        }
        playing_ = true;
        // Boundaries in [start, end): a block that starts on one sends it (tick 0 after FA).
        // ponytail: ticks come from the host's absolute position each block, so no drift builds up.
        const double ticks = std::ceil(ppqEnd * 24.0) - std::ceil(t.ppqStart * 24.0);
        const int n = static_cast<int>(std::min(ticks, static_cast<double>(kMaxClocksPerBlock)));
        for (int i = 0; i < n; ++i) {
            emit(kClock);
        }
        lastPpqEnd_ = ppqEnd;
    }

private:
    static constexpr double kTick = 1.0 / 24.0;
    bool playing_ = false;
    double lastPpqEnd_ = 0.0;
};

}  // namespace ms::midi_host
