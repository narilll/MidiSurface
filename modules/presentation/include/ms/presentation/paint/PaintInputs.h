#pragma once

#include "ms/design/Theme.h"
#include "ms/foundation/Geometry.h"
#include "ms/presentation/paint/DrawList.h"

#include <array>
#include <bitset>
#include <cstdint>
#include <string>

namespace ms::presentation {

// Painter inputs (ARCHITECTURE.md §7.4). Fast track: StaticPaintInput has no sizeClass, variant or
// colourMode. They name no model or registry type. Lengths in control-local pt. Thread: main.

enum class ControlVisualState : std::uint8_t { idle, touched, feedback };

struct StaticPaintInput {
    foundation::Size size;                         // the control's frame
    const design::ResolvedTheme* theme = nullptr;  // never null when painted
    design::SlotColours slot;                      // style.color resolved
    design::Rgba textColour;  // label control: style.color or color.text.primary; others primary
    std::string label;        // label row text, group title or label text; "" = none
    FontSpec labelFont;
    FontSpec valueFont;
    TextAlign align = TextAlign::left;  // label control (style.align); others left
    std::string anatomy;  // value of ControlPainter::anatomyProperty ("vertical", "toggle", ...)
    std::string variant;  // style.variant; "" = the type's default (group: ruled)
    bool fillCentre =
        false;  // style.fillOrigin == "center" (fader: from mid-travel; knob: from 12 o'clock)
    bool showValue = false;          // style.showValue resolved with the type's default
    bool hasInboundBinding = false;  // any binding with direction in or inout
    // xyPad axis legends printed under the field, "X · CC31" / "Y · CC32"; "" = none.
    std::string axisX;
    std::string axisY;
    int lowNote = 0;   // keyboard: lowNote; padGrid: baseNote (unshifted)
    int highNote = 0;  // keyboard: highNote; padGrid: baseNote + 15
    // sceneMorph: slot count, the slots that hold a scene (bit k - 1 = preset `preset-k`), and the
    // slots at the left (A) and right (B) end of the crossfader and the selected slot (1-based,
    // 0 = none).
    int slots = 0;
    std::uint32_t filledSlots = 0;
    int sceneA = 0;
    int sceneB = 0;
    int selected = 0;
    int stepTicks = 0;  // fader with scale steps: one tick per step (N >= 2); else the token count
    friend bool operator==(const StaticPaintInput&, const StaticPaintInput&) = default;
};

struct DynamicPaintInput {
    const StaticPaintInput* control = nullptr;  // the same control's static input, never null
    std::array<float, 2> position{0.F, 0.F};    // 0-1: [0] value or x, [1] y; drum pad [0] velocity
    ControlVisualState state = ControlVisualState::idle;  // never feedback while touched
    std::string valueText;     // formatted by presentation; "" = not drawn; xyPad: "X64 Y100"
    bool fineAdjust = false;   // fast track: always false
    float pressHighlight = 0;  // button: position[0] (fast track: no fades)
    float padLevel = 0;        // drum pad: position[0] (fast track: no decay)
    std::bitset<128> notes;    // keyboard, padGrid: sounding notes (shifted)
    int octave = 0;            // keyboard: octave shift
    bool hold = false;         // keyboard: HOLD latch on
    bool arp = false;          // keyboard: arpeggiator on
    bool more = false;         // keyboard: its arpeggiator panel is open (the ⋯ cell lit)
    bool repeat = false;       // padGrid: beat repeat latched on
    bool repeating = false;    // padGrid: repeat running (latched, or a finger on the rate strip)
    std::uint8_t rate = 3;     // padGrid: index into control_engine::kRepeatRates
    bool synced = false;       // padGrid: the repeat grid follows a MIDI clock
    friend bool operator==(const DynamicPaintInput&, const DynamicPaintInput&) = default;
};

}  // namespace ms::presentation
