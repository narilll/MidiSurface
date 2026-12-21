#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace ms::design {

// Resolved design tokens (DESIGN_SYSTEM.md), fast-track form: looked up by their DESIGN_SYSTEM.md
// names instead of TokenId. Lengths in pt, durations in ms, ratios plain. Immutable after
// construction; thread: any.

struct Rgba {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;
    friend bool operator==(const Rgba&, const Rgba&) = default;
};

// DESIGN_SYSTEM.md §5.2: the tokens palette.<slot>.base, .dim, .bright, .onColor.
struct SlotColours {
    Rgba base;
    Rgba dim;
    Rgba bright;
    Rgba onColor;
    friend bool operator==(const SlotColours&, const SlotColours&) = default;
};

class ResolvedTheme {
public:
    ResolvedTheme(std::map<std::string, Rgba, std::less<>> colours,
                  std::map<std::string, float, std::less<>> numbers);

    // e.g. "color.surface.raised", "palette.amber.base". Unknown: asserts in debug, magenta.
    [[nodiscard]] Rgba colour(std::string_view token) const;
    // e.g. "component.knob.sweepDegrees", "motion.duration.release". Unknown: asserts in debug, 0.
    [[nodiscard]] float number(std::string_view token) const;
    // True when the token exists (for optional tokens with a caller-side fallback).
    [[nodiscard]] bool hasColour(std::string_view token) const;
    [[nodiscard]] bool hasNumber(std::string_view token) const;
    // "palette.amber" or "amber"; an unknown slot gives amber.
    [[nodiscard]] SlotColours slot(std::string_view paletteRef) const;
    // Slots present, in DESIGN_SYSTEM.md §5.2 order (red ... gray), without "palette.".
    [[nodiscard]] std::vector<std::string> paletteSlots() const;

private:
    std::map<std::string, Rgba, std::less<>> colours_;
    std::map<std::string, float, std::less<>> numbers_;
};

// The default dark theme `builtin.dark` with every MVP token (WP-06).
[[nodiscard]] ResolvedTheme builtinDark();

}  // namespace ms::design
