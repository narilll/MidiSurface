#pragma once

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
// backwards jump while playing (loop, relocate), one F8 per 1/24 beat the block crosses, nothing
// while stopped. Pure arithmetic; render thread only.
class HostClock {
public:
    static constexpr std::uint8_t kStart = 0xFA;
    static constexpr std::uint8_t kClock = 0xF8;

    // Calls emit(std::uint8_t status) for each byte, in order. emit must not allocate.
    template <class Emit>
    void process(const HostTransport& t, Emit&& emit) noexcept {
        if (!t.playing) {
            playing_ = false;
            return;
        }
        if (!playing_ || t.ppqStart < lastPpqEnd_ - kTick) {
            emit(kStart);
        }
        playing_ = true;
        const double beats =
            (t.bpm > 0.0 && t.blockSeconds > 0.0) ? t.bpm / 60.0 * t.blockSeconds : 0.0;
        const double ppqEnd = t.ppqStart + beats;
        // ponytail: ticks come from the host's absolute position each block, so no drift builds up.
        const double ticks = std::floor(ppqEnd * 24.0) - std::floor(t.ppqStart * 24.0);
        for (double i = 0; i < ticks; ++i) {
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
