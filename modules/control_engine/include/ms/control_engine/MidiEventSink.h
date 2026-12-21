#pragma once

#include "ms/foundation/TimePoint.h"
#include "ms/mapping/CompiledSurface.h"
#include "ms/midi/MidiEvent.h"
#include "ms/model/Project.h"

#include <cstdint>

namespace ms::control_engine {

// ARCHITECTURE.md §7.3. No operator==: midi::MidiEvent has none.
struct OutgoingMidi {
    model::LogicalPortId port;
    midi::MidiEvent event;
    foundation::TimePoint cause;
    mapping::BindingIndex binding = mapping::kNoBinding;
    std::uint32_t generation = 0;  // CompiledSurface::generation, for the monitor entry
};

// Outgoing typed events (port; implemented by application::RouterSink).
class MidiEventSink {
public:
    MidiEventSink() = default;
    MidiEventSink(const MidiEventSink&) = delete;
    MidiEventSink& operator=(const MidiEventSink&) = delete;
    MidiEventSink(MidiEventSink&&) = delete;
    MidiEventSink& operator=(MidiEventSink&&) = delete;
    virtual ~MidiEventSink() = default;

    virtual void send(const OutgoingMidi& message) noexcept = 0;  // Thread: main; keeps call order
};

}  // namespace ms::control_engine
