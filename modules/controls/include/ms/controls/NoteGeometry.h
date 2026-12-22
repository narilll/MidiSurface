#pragma once

#include "ms/foundation/Geometry.h"

#include <optional>
#include <string>
#include <vector>

namespace ms::controls {

// Key and pad geometry of the noteEvents controls, shared by their behaviours (hit testing) and
// painters (presentation), so a key is hit where it is drawn. Control-local pt. Thread: any.

// "C3" for 60 (DATA_MODEL.md §4.8), "C#3" for 61, "C-2" for 0.
[[nodiscard]] std::string noteName(int note);
[[nodiscard]] bool isWhiteKey(int note);

// ---- keyboard (UI_UX_SPEC.md §7.8, DESIGN_SYSTEM.md §11.7)

// The octave row on top: −, the readout, +, ARP, ⋯ (the arpeggiator panel) and HOLD at the right
// end (keyboard only); keys below.
inline constexpr float kOctaveRowHeight = 32;        // component.keyboard.octaveRowHeight
inline constexpr float kOctaveButtonWidth = 44;      // component.keyboard.octaveButtonWidth
inline constexpr float kHoldButtonWidth = 56;        // component.keyboard.holdButtonWidth (ARP too)
inline constexpr float kMoreButtonWidth = 44;        // component.keyboard.moreButtonWidth
inline constexpr float kBlackKeyWidthRatio = 0.6F;   // component.keyboard.blackKeyWidthRatio
inline constexpr float kBlackKeyHeightRatio = 0.6F;  // component.keyboard.blackKeyHeightRatio

struct KeyboardLayout {
    foundation::Rect octaveDown;
    foundation::Rect readout;
    foundation::Rect octaveUp;
    foundation::Rect arp;   // keyboard: arpeggiator cell left of ⋯; empty for padGrid
    foundation::Rect more;  // keyboard: the ⋯ cell between ARP and HOLD; empty for padGrid
    foundation::Rect hold;  // keyboard: latch cell at the right end; empty for padGrid
    foundation::Rect keys;
};
[[nodiscard]] KeyboardLayout keyboardLayout(foundation::Size size);

struct Key {
    int note = 0;  // unshifted
    foundation::Rect rect;
    bool black = false;
};
// lowNote..highNote over `area`: white keys of equal width, black keys centred on the boundary
// between their neighbours. White keys first, then black (draw order).
[[nodiscard]] std::vector<Key> keyboardKeys(foundation::Rect area, int lowNote, int highNote);
// The key under `p`, black keys first; nullopt outside `area`.
[[nodiscard]] std::optional<int> keyAt(foundation::Rect area, int lowNote, int highNote,
                                       foundation::Point p);

// ---- padGrid: the bank row on top as on the keyboard (− / readout / +), then 4 × 4 cells; pad 0
// bottom-left, left to right, then upward (MPC layout). One bank step shifts the grid by 16 notes.

inline constexpr int kPadColumns = 4;
inline constexpr int kPadRows = 4;
inline constexpr int kPadCount = kPadColumns * kPadRows;
// The beat-repeat strip right of the pads, the full pad-area height: the REPEAT cell on top, then
// one cell per rate (7 equal cells). The bank row on top spans the whole width.
inline constexpr float kRateStripWidth = 56;  // component.padGrid.rateStripWidth
inline constexpr int kRateCells = 6;          // control_engine::kRepeatRates.size()

// octaveDown / readout / octaveUp are the bank −, readout and +; `keys` is the pad area.
struct PadGridLayout : KeyboardLayout {
    foundation::Rect repeat;  // the REPEAT cell
    foundation::Rect rates;   // the rate cells together, below `repeat`
};
[[nodiscard]] PadGridLayout padGridLayout(foundation::Size size);
// The cell of rate index `rate` (kRepeatRates order, 0 = 1/4 slowest): fastest on top.
[[nodiscard]] foundation::Rect rateRect(foundation::Size size, int rate);
// The rate index under height `y` (control-local), clamped to the strip ends.
[[nodiscard]] int rateAt(foundation::Size size, float y);
[[nodiscard]] foundation::Rect padRect(foundation::Size size, int pad);
// The cell under `p`, clamped into the grid.
[[nodiscard]] int padAt(foundation::Size size, foundation::Point p);

}  // namespace ms::controls
