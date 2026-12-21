#pragma once

#include <cstdint>

namespace ms::control_engine {

// Who wrote a channel value (ARCHITECTURE.md §5.9, MIDI_SPEC.md §6.2). In prose the documents write
// `ValueOrigin::gesture`; in code every origin is a factory call. `inbound` carries the index of
// the binding that produced the value; from T-069 that is the compiled binding index (a plain
// integer here because `mapping` does not exist yet). `none` is the origin of a channel nobody has
// written.
class ValueOrigin {
public:
    enum class Kind : std::uint8_t { none, gesture, inbound, preset };

    constexpr ValueOrigin() = default;

    [[nodiscard]] static constexpr ValueOrigin gesture() noexcept {
        return ValueOrigin{Kind::gesture, 0};
    }
    [[nodiscard]] static constexpr ValueOrigin preset() noexcept {
        return ValueOrigin{Kind::preset, 0};
    }
    [[nodiscard]] static constexpr ValueOrigin inbound(std::uint32_t binding) noexcept {
        return ValueOrigin{Kind::inbound, binding};
    }

    [[nodiscard]] constexpr Kind kind() const noexcept { return kind_; }
    // The binding of an inbound origin; 0 for every other kind.
    [[nodiscard]] constexpr std::uint32_t binding() const noexcept { return binding_; }

    // One 64-bit word, so that ValueStore keeps an origin in a single lock-free atomic.
    [[nodiscard]] constexpr std::uint64_t toBits() const noexcept {
        return (static_cast<std::uint64_t>(kind_) << 32U) | binding_;
    }
    [[nodiscard]] static constexpr ValueOrigin fromBits(std::uint64_t bits) noexcept {
        return ValueOrigin{static_cast<Kind>(bits >> 32U),
                           static_cast<std::uint32_t>(bits & 0xFFFFFFFFU)};
    }

    friend constexpr bool operator==(const ValueOrigin&, const ValueOrigin&) = default;

private:
    constexpr ValueOrigin(Kind kind, std::uint32_t binding) noexcept
        : kind_(kind), binding_(binding) {}

    Kind kind_ = Kind::none;
    std::uint32_t binding_ = 0;
};

}  // namespace ms::control_engine
