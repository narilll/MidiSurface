#pragma once

#include "ms/foundation/Result.h"
#include "ms/midi/EncodedBytes.h"
#include "ms/midi/MidiEvent.h"

namespace ms::midi {

// Strategy for a MIDI wire protocol (ARCHITECTURE.md §7.4, ADR-09); not a port. Midi1Codec is
// the only implementation; a Universal MIDI Packet codec comes later. T-015 adds decoding.
class MidiCodec {
public:
    MidiCodec() = default;
    MidiCodec(const MidiCodec&) = delete;
    MidiCodec& operator=(const MidiCodec&) = delete;
    MidiCodec(MidiCodec&&) = delete;
    MidiCodec& operator=(MidiCodec&&) = delete;
    virtual ~MidiCodec() = default;

    // One event to the bytes of one send; see MidiEncoder for the error contract.
    [[nodiscard]] virtual foundation::Result<EncodedBytes> encode(const MidiEvent& event) const = 0;
};

}  // namespace ms::midi
