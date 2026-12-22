#pragma once

#include "ms/foundation/TimePoint.h"

#include <chrono>
#include <cstdint>
#include <optional>

namespace ms::control_engine {

// One 24 ppqn tick position for beat repeat (MIDI_SPEC.md §8.3). With a MIDI clock the position is
// the count of F8 received; without one (never seen, or none for kClockTimeout) it advances at the
// app tempo from the last tick, so the grid keeps its count and phase when the clock goes away.
// Thread: main.
class TickSource {
public:
    static constexpr std::chrono::milliseconds kClockTimeout{500};
    static constexpr int kTicksPerBeat = 24;

    void clock(foundation::TimePoint now) {
        if (!synced(now)) {
            count_ = position(now);  // a clock appearing or returning: carry on, no backward jump
        }
        ++count_;
        lastTick_ = now;
        lastClock_ = now;
    }
    // Start: the first F8 after it is tick 0 (the DAW bar). Continue and Stop change nothing.
    void start(foundation::TimePoint now) {
        count_ = -1;
        lastTick_ = now;
        lastClock_ = now;
    }

    [[nodiscard]] bool synced(foundation::TimePoint now) const {
        return lastClock_ && now - *lastClock_ <= kClockTimeout;
    }

    [[nodiscard]] std::int64_t position(foundation::TimePoint now) {
        if (synced(now)) {
            return count_;
        }
        if (!lastTick_) {
            lastTick_ = now;
        }
        // elapsed / (2.5e9 ns / bpm) ticks; exact in integers.
        const auto elapsed = (now - *lastTick_).count();
        return count_ + (elapsed * bpm_ / 2'500'000'000);
    }

    // Rebases, so the position does not jump.
    void setBpm(int bpm, foundation::TimePoint now) {
        count_ = position(now);
        lastTick_ = now;
        bpm_ = bpm;
    }

    // Internal tempo only: moves the position to the next multiple of a beat at `now`, so a first
    // press gets hits at exactly press + n · step.
    void align(foundation::TimePoint now) {
        if (synced(now)) {
            return;
        }
        const auto p = position(now);
        count_ = ((p + kTicksPerBeat - 1) / kTicksPerBeat) * kTicksPerBeat;
        lastTick_ = now;
    }

private:
    std::int64_t count_ = 0;
    std::optional<foundation::TimePoint> lastTick_;
    std::optional<foundation::TimePoint> lastClock_;
    std::int64_t bpm_ = 120;
};

}  // namespace ms::control_engine
