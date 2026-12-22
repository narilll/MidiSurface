#pragma once

#include "ms/presentation/paint/DrawList.h"
#include "ms/presentation/paint/PaintInputs.h"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ms::presentation {

// One painter per control type (ARCHITECTURE.md §7.4): pure functions. Thread: main.
struct ControlPainter {
    void (*paintStatic)(const StaticPaintInput&, DrawList& out) = nullptr;
    void (*paintDynamic)(const DynamicPaintInput&, DrawList& out) = nullptr;
    // props key that selects the anatomy ("orientation" for fader, "behavior" for button); empty
    // if the type has one anatomy. Points to static storage.
    std::string_view anatomyProperty;
    friend bool operator==(const ControlPainter&, const ControlPainter&) = default;
};

// Filled once at start-up, then read-only. Thread: main while filling, any once filled.
class PainterRegistry {
public:
    // A second add for the same type replaces the first.
    void add(std::string type, ControlPainter painter) {
        for (auto& [t, p] : painters_) {
            if (t == type) {
                p = painter;
                return;
            }
        }
        painters_.emplace_back(std::move(type), painter);
    }
    // nullptr when the type has no painter.
    [[nodiscard]] const ControlPainter* find(std::string_view type) const {
        for (const auto& [t, p] : painters_) {
            if (t == type) {
                return &p;
            }
        }
        return nullptr;
    }

private:
    std::vector<std::pair<std::string, ControlPainter>> painters_;
};

// knob, fader, button, xyPad, drumPad, label, group (WP-06), keyboard, padGrid.
void registerBuiltinPainters(PainterRegistry& registry);

// Value text of DESIGN_SYSTEM.md: position 0-1 mapped to displayMin..displayMax, `decimals` places,
// unit appended; at most 12 glyphs (WP-06).
// A value text that does not fit `maxWidth` loses its unit ("-inf dB" -> "-inf", "2.5 kHz" ->
// "2.5k") before the painter would cut it with an ellipsis.
[[nodiscard]] std::string fitValue(const std::string& text, float maxWidth, float fontSize);

[[nodiscard]] std::string formatValue(double position, double displayMin, double displayMax,
                                      int decimals, std::string_view unit);

}  // namespace ms::presentation
