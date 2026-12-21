#pragma once

#include "ms/foundation/Result.h"

#include <cstdint>
#include <type_traits>

namespace ms::midi {

// MIDI_SPEC.md §15.3.
inline constexpr std::uint32_t kSysExMaxBytes = 4096;

// MIDI_SPEC.md §3. Closed set: a new kind is a reviewed change (ARCHITECTURE.md §14.2).
enum class MessageKind : std::uint8_t {
    noteOn,
    noteOff,
    polyPressure,
    controlChange,
    controlChange14,
    programChange,
    channelPressure,
    pitchBend,
    nrpn,
    rpn,
    sysEx,
    realtime
};

struct Channel {
    std::uint8_t number;  // 1-16; 0 only for sysEx and realtime
};

enum class EventFlag : std::uint8_t {
    none = 0,
    lsbPending = 1,
    dataIncrement = 2,
    dataDecrement = 4,
    truncated = 8
};

// Valid only during the delivering call.
struct SysExView {
    const std::uint8_t* data;
    std::uint32_t size;
    std::uint32_t totalSize;
};

// The single typed message value between midi, routing, mapping, control_engine and diagnostics.
// Trivially copyable, never allocates. Build one through the factories, which enforce the
// invariants of MIDI_SPEC.md §3 and return ErrorCategory::midi on a violation; the other modules
// may therefore assume them. Parameters are `int` so that an out-of-range number is representable.
struct MidiEvent {
    MessageKind kind = MessageKind::noteOn;
    Channel channel{0};
    std::uint16_t index = 0;  // note, controller, parameter or program; realtime: status byte
    std::uint32_t value = 0;  // velocity, pressure, data value; 0 where unused
    std::uint8_t bits = 7;    // value bit width: 7 or 14 (32 reserved for MIDI 2.0)
    std::uint8_t flags = 0;   // EventFlag bits
    SysExView sysex{nullptr, 0, 0};

    using Made = foundation::Result<MidiEvent>;

    // velocity 1-127: velocity 0 is a noteOff, never a noteOn.
    [[nodiscard]] static Made noteOn(Channel ch, int note, int velocity);
    [[nodiscard]] static Made noteOff(Channel ch, int note, int releaseVelocity);
    [[nodiscard]] static Made polyPressure(Channel ch, int note, int pressure);
    [[nodiscard]] static Made controlChange(Channel ch, int controller, int value);
    // msbController 0-31, value 0-16383; flag none or lsbPending.
    [[nodiscard]] static Made controlChange14(Channel ch, int msbController, int value,
                                              EventFlag flag = EventFlag::none);
    [[nodiscard]] static Made programChange(Channel ch, int program);
    [[nodiscard]] static Made channelPressure(Channel ch, int pressure);
    // value 0-16383, centre 8192.
    [[nodiscard]] static Made pitchBend(Channel ch, int value);
    // parameter 0-16383; value 0-127 if bits is 7, 0-16383 if 14; flag none, dataIncrement or
    // dataDecrement (received events only, value 0), or lsbPending when bits is 14.
    [[nodiscard]] static Made nrpn(Channel ch, int parameter, int value, int bits,
                                   EventFlag flag = EventFlag::none);
    [[nodiscard]] static Made rpn(Channel ch, int parameter, int value, int bits,
                                  EventFlag flag = EventFlag::none);
    // Bytes between F0 and F7: every byte 0-127, size <= kSysExMaxBytes, totalSize >= size.
    // `truncated` is set when totalSize > size. The event does not own `data`.
    [[nodiscard]] static Made sysEx(const std::uint8_t* data, std::uint32_t size,
                                    std::uint32_t totalSize);
    // status F8, FA, FB, FC, FE or FF.
    [[nodiscard]] static Made realtime(int status);
};

static_assert(std::is_trivially_copyable_v<MidiEvent>);

}  // namespace ms::midi
