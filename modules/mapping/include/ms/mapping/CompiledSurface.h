#pragma once

#include "ms/foundation/Result.h"
#include "ms/model/Project.h"
#include "ms/registry/ControlTypeRegistry.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ms::mapping {

// The project compiled for the engine (WP-04). Values in the ValueStore are positions 0-1;
// `forward` (invert) runs before RangeMapping (ARCHITECTURE.md §8(a) step 4). Linear only (fast
// track: no CurveRegistry). Values; thread: any.

using ChannelIndex = std::uint32_t;
using BindingIndex = std::uint32_t;
inline constexpr BindingIndex kNoBinding = 0xFFFFFFFFU;

// MIDI_SPEC.md §6.1, §6.2.
struct RangeMapping {
    std::uint16_t min = 0;
    std::uint16_t max = 127;  // min > max: reversed range

    [[nodiscard]] std::uint16_t toRaw(double v) const;           // v 0-1
    [[nodiscard]] double toNormalised(std::uint16_t raw) const;  // 0-1
    [[nodiscard]] std::uint8_t noteVelocity(double v) const;     // 1-127 for a note on
    friend bool operator==(const RangeMapping&, const RangeMapping&) = default;
};

// programEvent: programChange with a fixed program. noteStream: the keyboard binding form (a note
// per key of a noteEvents channel; `number` unused, `range.max` is the velocity).
enum class TargetKind : std::uint8_t {
    note,
    cc,
    programValue,
    programEvent,
    pitchBend,
    channelPressure,
    noteStream
};

struct ChannelInfo {
    model::ControlId control;
    std::string channel;  // value channel name, e.g. "x"
    registry::ChannelKind kind = registry::ChannelKind::continuous;
    bool invert = false;      // the control's `invert` property
    double defaultValue = 0;  // position 0-1: the `defaultValue` property through `inverse`
    friend bool operator==(const ChannelInfo&, const ChannelInfo&) = default;
};

// `number`: note, controller or fixed program (0 where unused). `midiChannel`: 1-16, the message's
// or defaults.channel. `port`: the effective port (defaults.port).
struct OutgoingBinding {
    BindingIndex binding = kNoBinding;
    ChannelIndex channel = 0;
    model::LogicalPortId port;
    TargetKind kind = TargetKind::cc;
    std::uint8_t midiChannel = 1;
    std::uint8_t number = 0;
    RangeMapping range;
    friend bool operator==(const OutgoingBinding&, const OutgoingBinding&) = default;
};
struct IncomingMatch {
    BindingIndex binding = kNoBinding;
    ChannelIndex channel = 0;
    model::LogicalPortId port;
    TargetKind kind = TargetKind::cc;
    std::uint8_t midiChannel = 1;
    std::uint8_t number = 0;
    RangeMapping range;
    friend bool operator==(const IncomingMatch&, const IncomingMatch&) = default;
};

struct BindingInfo {
    model::ControlId control;
    model::BindingId id;
    friend bool operator==(const BindingInfo&, const BindingInfo&) = default;
};

struct CompiledSurface {
    std::uint32_t generation = 0;
    // Controls of every page in project pre-order, channels in declaration order.
    std::vector<ChannelInfo> channels;
    std::vector<BindingInfo> bindings;      // indexed by BindingIndex
    std::vector<OutgoingBinding> outgoing;  // sorted by channel, then binding array order
    std::vector<IncomingMatch> incoming;    // sorted by (kind, midiChannel, number)

    [[nodiscard]] std::optional<ChannelIndex> channelOf(const model::ControlId& control,
                                                        std::string_view channel) const {
        for (std::size_t i = 0; i < channels.size(); ++i) {
            if (channels[i].control == control && channels[i].channel == channel) {
                return static_cast<ChannelIndex>(i);
            }
        }
        return std::nullopt;
    }
    friend bool operator==(const CompiledSurface&, const CompiledSurface&) = default;
};

[[nodiscard]] foundation::Result<CompiledSurface>
compile(const model::Project& project, const registry::ControlTypeRegistry& types,
        std::uint32_t generation);

// Position → value before the range mapping, and back.
[[nodiscard]] inline double forward(const ChannelInfo& channel, double position) {
    return channel.invert ? 1.0 - position : position;
}
[[nodiscard]] inline double inverse(const ChannelInfo& channel, double v) {
    return channel.invert ? 1.0 - v : v;
}

}  // namespace ms::mapping
