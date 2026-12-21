#pragma once

#include "ms/midi/MidiCodec.h"
#include "ms/midi/MidiEncoder.h"

namespace ms::midi {

// MIDI 1.0 byte stream codec (MIDI_SPEC.md §3). Owns the encoder; T-015 adds the decoder.
class Midi1Codec final : public MidiCodec {
public:
    [[nodiscard]] foundation::Result<EncodedBytes> encode(const MidiEvent& event) const override;

private:
    MidiEncoder encoder_;
};

}  // namespace ms::midi
