#pragma once

#include "ms/foundation/Result.h"
#include "ms/midi/EncodedBytes.h"
#include "ms/midi/MidiEvent.h"

namespace ms::midi {

// MidiEvent to MIDI 1.0 wire bytes (MIDI_SPEC.md §4.1). Stateless and allocation-free on success;
// never uses running status. Encodes the kinds marked `MVP`; the others return
// ErrorCategory::unsupported, code `midi.kind_unsupported`, path `kind` (ARCHITECTURE.md §5.2).
// The event must come from a MidiEvent factory, whose invariants the encoder relies on.
class MidiEncoder {
public:
    [[nodiscard]] foundation::Result<EncodedBytes> encode(const MidiEvent& event) const;
};

}  // namespace ms::midi
