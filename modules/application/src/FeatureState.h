#pragma once

#include "ms/application/AppFacade.h"

#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace ms::application {

inline constexpr std::chrono::seconds kLearnTimeout{30};  // MIDI_SPEC §15.3
inline constexpr std::size_t kMonitorHistory = 2000;

// Learn and monitor state of the facade (R2-05). Thread: main.
struct FeatureState {
    std::optional<LearnTarget> learn;
    foundation::TimePoint learnSince;
    std::string learnMessage;
    std::function<void()> emitChanged;          // AppFacade::changed.emit, set by armLearn
    std::vector<midi::MidiEvent> learnPending;  // inbound events of this frame, applied at its end

    std::deque<MonitorEntry> monitor;
    std::uint64_t monitorCount = 0;
};

}  // namespace ms::application
