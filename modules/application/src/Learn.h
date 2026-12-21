#pragma once

// MIDI learn detection (MIDI_SPEC §11.1, §11.2, MVP rows). DEP: lives in application, not
// mapping, because inbound is drained on main in the facade. Pure functions.

#include "ms/midi/MidiEvent.h"
#include "ms/model/Project.h"
#include "ms/registry/ControlTypeRegistry.h"

#include <cstdint>
#include <optional>
#include <string>

namespace ms::application {

enum class LearnKind : std::uint8_t { note, cc, programChange, pitchBend, channelPressure };

struct LearnCandidate {
    LearnKind kind = LearnKind::cc;
    std::uint8_t channel = 1;  // 1-16
    std::uint8_t number = 0;   // note, controller or program
};

// The first-candidate table of §11.2; noteOff, realtime, sysEx and every V1 kind do not qualify.
[[nodiscard]] std::optional<LearnCandidate> qualifyLearn(const midi::MidiEvent& event);

// `binding` with the captured message; the channel is written to the message. A continuous source
// takes programChange without program, a binary or gate source with the program and direction out.
// range is dropped for event messages and when it exceeds the new resolution.
[[nodiscard]] model::Binding applyLearn(model::Binding binding, const LearnCandidate& candidate,
                                        registry::ChannelKind source);

[[nodiscard]] std::string learnSummary(const LearnCandidate& candidate);  // "CC 74 ch 1"

}  // namespace ms::application
