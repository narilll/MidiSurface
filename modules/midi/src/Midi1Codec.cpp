#include "ms/midi/Midi1Codec.h"

namespace ms::midi {

foundation::Result<EncodedBytes> Midi1Codec::encode(const MidiEvent& event) const {
    return encoder_.encode(event);
}

}  // namespace ms::midi
