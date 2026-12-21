#include "ms/midi/MidiEncoder.h"

#include <cstdint>
#include <string>

namespace ms::midi {

namespace {

using foundation::Error;
using foundation::ErrorCategory;

// The factories guarantee channel 1-16 and data in range; the masks only keep a hand-built
// event from producing a byte of the wrong class.
std::uint8_t status(std::uint8_t high, const MidiEvent& e) {
    return static_cast<std::uint8_t>(high | ((e.channel.number - 1U) & 0x0FU));
}
std::uint8_t data(std::uint32_t v) { return static_cast<std::uint8_t>(v & 0x7FU); }

EncodedBytes message(std::uint8_t statusByte, std::uint8_t d1) {
    EncodedBytes out;
    out.push(statusByte);
    out.push(d1);
    return out;
}

EncodedBytes message(std::uint8_t statusByte, std::uint8_t d1, std::uint8_t d2) {
    EncodedBytes out = message(statusByte, d1);
    out.push(d2);
    return out;
}

}  // namespace

foundation::Result<EncodedBytes> MidiEncoder::encode(const MidiEvent& event) const {
    switch (event.kind) {
    case MessageKind::noteOn:
        return message(status(0x90, event), data(event.index), data(event.value));
    case MessageKind::noteOff:
        return message(status(0x80, event), data(event.index), data(event.value));
    case MessageKind::controlChange:
        return message(status(0xB0, event), data(event.index), data(event.value));
    case MessageKind::programChange:
        return message(status(0xC0, event), data(event.index));
    case MessageKind::channelPressure:
        return message(status(0xD0, event), data(event.value));
    case MessageKind::pitchBend:  // LSB first (MIDI_SPEC.md §4.9)
        return message(status(0xE0, event), data(event.value), data(event.value >> 7));
    case MessageKind::polyPressure:  // the V1 kinds, until E-31
    case MessageKind::controlChange14:
    case MessageKind::nrpn:
    case MessageKind::rpn:
    case MessageKind::sysEx:
    case MessageKind::realtime:
        break;
    }
    return Error{ErrorCategory::unsupported,
                 "midi.kind_unsupported",
                 "the encoder does not encode message kind " +
                     std::to_string(static_cast<unsigned>(event.kind)) + " yet",
                 "kind",
                 {}};
}

}  // namespace ms::midi
