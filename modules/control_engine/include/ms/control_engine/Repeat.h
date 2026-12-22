#pragma once

#include <array>
#include <cstdint>

namespace ms::control_engine {

// Beat-repeat rates of the drum grid (MIDI_SPEC.md §8.3): the grid spacing in MIDI clock ticks
// (24 per quarter note). Every value divides 24, so a grid aligned to a beat serves every rate.
struct RepeatRate {
    const char* label;
    int ticks;
};

inline constexpr std::array<RepeatRate, 6> kRepeatRates{
    {{"1/4", 24}, {"1/8", 12}, {"1/8T", 8}, {"1/16", 6}, {"1/16T", 4}, {"1/32", 3}}};
inline constexpr std::uint8_t kDefaultRepeatRate = 3;  // 1/16

}  // namespace ms::control_engine
