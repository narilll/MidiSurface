#pragma once

#include "EditorStyle.h"

#include <juce_graphics/juce_graphics.h>

#include <algorithm>
#include <cmath>
#include <string_view>

namespace ms::ui_juce::estyle {

// Palette icons (DESIGN_SYSTEM.md §10.2, §12.2): small line drawings of the control, one colour,
// `stroke.regular` scaled to the icon size. Drawn in `area` (square). Thread: main.
inline void drawPaletteIcon(juce::Graphics& g, std::string_view id, juce::Rectangle<float> area,
                            juce::Colour colour, float stroke) {
    const float u = area.getWidth() / 24.F;  // the 24 pt design grid
    const auto at = [&](float x, float y) {
        return juce::Point<float>{area.getX() + (x * u), area.getY() + (y * u)};
    };
    const auto box = [&](float x, float y, float w, float h) {
        return juce::Rectangle<float>{at(x, y).x, at(x, y).y, w * u, h * u};
    };
    const float line = stroke * u;
    g.setColour(colour);
    const auto outline = [&](juce::Rectangle<float> r, float radius = 2.F) {
        g.drawRoundedRectangle(r, radius * u, line);
    };
    const auto fill = [&](juce::Rectangle<float> r, float radius = 1.F) {
        g.fillRoundedRectangle(r, radius * u);
    };
    const auto stroked = [&](float x1, float y1, float x2, float y2) {
        g.drawLine({at(x1, y1), at(x2, y2)}, line);
    };
    // A fader: a track with a fill and a cap; `centre` fills from the middle, with a tick.
    const auto fader = [&](bool horizontal, bool centre) {
        constexpr float len = 20.F;
        constexpr float w = 6.F;
        const float cap = centre ? 0.75F : 0.6F;  // cap position along the track, 0-1
        if (horizontal) {
            outline(box(2, 9, len, w), 3);
            const float from = centre ? 0.5F : 0.F;
            fill(box(2 + (std::min(from, cap) * len), 9, std::abs(cap - from) * len, w), 3);
            if (centre) {
                stroked(12, 6, 12, 18);
            }
            fill(box(2 + (cap * len) - 1, 5, 2, 14), 1);
        } else {
            outline(box(9, 2, w, len), 3);
            const float from = centre ? 0.5F : 0.F;
            fill(box(9, 2 + ((1 - std::max(from, cap)) * len), w, std::abs(cap - from) * len), 3);
            if (centre) {
                stroked(6, 12, 18, 12);
            }
            fill(box(5, 2 + ((1 - cap) * len) - 1, 14, 2), 1);
        }
    };

    if (id == "ctl.knob" || id == "ctl.knobBipolar") {
        juce::Path arc;
        arc.addCentredArc(at(12, 12).x, at(12, 12).y, 9 * u, 9 * u, 0,
                          juce::degreesToRadians(-135.F), juce::degreesToRadians(135.F), true);
        g.strokePath(arc, juce::PathStrokeType{line, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded});
        stroked(12, 12, id == "ctl.knob" ? 16.5F : 12.F, id == "ctl.knob" ? 7.5F : 3.F);
        g.fillEllipse(box(10, 10, 4, 4));
    } else if (id == "ctl.fader") {
        fader(false, false);
    } else if (id == "ctl.faderH") {
        fader(true, false);
    } else if (id == "ctl.faderBipolar") {
        fader(false, true);
    } else if (id == "ctl.faderBipolarH") {
        fader(true, true);
    } else if (id == "ctl.button") {
        outline(box(2, 6, 20, 12), 4);
        fill(box(7, 10, 10, 4), 2);
    } else if (id == "ctl.xyPad") {
        outline(box(3, 3, 18, 18), 3);
        stroked(12, 3, 12, 21);
        stroked(3, 12, 21, 12);
        g.fillEllipse(box(14, 6, 4, 4));
    } else if (id == "ctl.drumPad") {
        outline(box(3, 3, 18, 18), 4);
        fill(box(7, 7, 10, 10), 3);
    } else if (id == "ctl.keyboard") {
        outline(box(2, 6, 20, 13), 2);
        for (const float x : {6.F, 10.F, 14.F, 18.F}) {
            stroked(x, 12.5F, x, 19);
        }
        for (const float x : {5.F, 9.F, 15.F}) {
            fill(box(x, 6, 2.5F, 7), 0.5F);
        }
    } else if (id == "ctl.padGrid") {
        for (const float x : {3.F, 8.5F, 14.F, 19.5F}) {
            for (const float y : {3.F, 8.5F, 14.F, 19.5F}) {
                fill(box(x - 1.5F, y - 1.5F, 3.5F, 3.5F), 1);
            }
        }
    } else if (id == "ctl.sceneMorph") {
        for (const float x : {3.F, 8.5F, 14.F, 19.5F}) {
            fill(box(x - 1.5F, 4, 3.5F, 7), 1);
        }
        stroked(3, 17, 21, 17);
        fill(box(10, 14, 4, 6), 1);
    } else if (id == "ctl.label") {
        stroked(4, 8, 20, 8);
        stroked(4, 13, 16, 13);
        stroked(4, 18, 12, 18);
    } else if (id == "ctl.group") {
        juce::Path dashed;
        dashed.addRoundedRectangle(box(2, 4, 20, 16), 3 * u);
        const float dash[] = {3 * u, 2 * u};
        juce::Path out;
        juce::PathStrokeType{line}.createDashedStroke(out, dashed, dash, 2);
        g.fillPath(out);
        outline(box(6, 8, 5, 8), 1);
        outline(box(13, 8, 5, 8), 1);
    }
}

}  // namespace ms::ui_juce::estyle
