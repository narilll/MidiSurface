#pragma once

#include "ms/design/Theme.h"
#include "ms/foundation/Geometry.h"
#include "ms/routing/MidiPorts.h"
#include "ms/routing/Router.h"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace ms::presentation {

// Screen chrome geometry and status texts shared by every screen (UI_UX_SPEC §10.5, DESIGN_SYSTEM
// §12.0). Pure functions of their arguments and the theme's component.chrome tokens. Thread: any.

// Platform safe-area insets of the window, in pt (0 where the platform reports none).
struct Insets {
    float top = 0;
    float left = 0;
    float bottom = 0;
    float right = 0;
    friend bool operator==(const Insets&, const Insets&) = default;
};

// Where the chrome of a screen goes, in window pt (UX-RESP-14..17).
struct ScreenFrame {
    foundation::Rect topBar;     // Library header row
    foundation::Rect body;       // floating panels and screen content, inset from the sides
    foundation::Rect bottomBar;  // bottom-centre capsule row, clear of the bottom corners
    // The fixed top strip of Performance and Edit Mode (DESIGN_SYSTEM §12.10): its content row,
    // stripHeight high at the top inset, from barLeading to barTrailing. The strip's fill runs
    // from the window top across the full width to strip.bottom().
    foundation::Rect strip;
    foundation::Rect surface;  // Performance surface: the safe area below the strip
    friend bool operator==(const ScreenFrame&, const ScreenFrame&) = default;
};

[[nodiscard]] ScreenFrame screenFrame(foundation::Size window, Insets platform,
                                      const design::ResolvedTheme& theme);

// The system-owned corner boxes (window controls top-left, corner gestures bottom-left, resize
// grip bottom-right) in which no chrome control may lie.
[[nodiscard]] std::array<foundation::Rect, 3> cornerZones(foundation::Size window,
                                                          const design::ResolvedTheme& theme);

// Library card grid (UX-LIB-01): as many columns as fit with cards at least cardMinWidth wide.
struct CardGrid {
    std::size_t columns = 1;
    float cardWidth = 0;
    float gap = 0;
    friend bool operator==(const CardGrid&, const CardGrid&) = default;
};
[[nodiscard]] CardGrid cardGrid(float width, const design::ResolvedTheme& theme);

// Toolbar overflow (UI_UX_SPEC §4.3): which items stay visible when `available` pt must hold the
// items, the gaps between them and the always-visible `more` button. Items leave in order of
// priority, highest number first; equal priorities leave right to left. Priority 1 never leaves.
[[nodiscard]] std::vector<bool> toolbarFit(const std::vector<float>& widths,
                                           const std::vector<int>& priorities, float available,
                                           float gap, float moreWidth);

// The floating selection action bar (UX-SEL-10): centred above the selection, below it when the
// space above is too small, kept inside `bounds`.
[[nodiscard]] foundation::Rect selectionBarRect(foundation::Rect selection, foundation::Size bar,
                                                foundation::Rect bounds, float gap);

// Status symbol and texts of the connection indicator (DESIGN_SYSTEM §12.9).
enum class LinkState : std::uint8_t { connected, partial, missing, none };
[[nodiscard]] LinkState linkState(routing::PortStatus input, routing::PortStatus output);
[[nodiscard]] const char* linkColourToken(LinkState state);
[[nodiscard]] const char* portStatusText(routing::PortStatus status);  // UX-CONN-03
// Short endpoint text: the output's name, else the input's, else "No MIDI port".
[[nodiscard]] std::string shortPortText(const std::optional<routing::EndpointRef>& input,
                                        const std::optional<routing::EndpointRef>& output);

// One item of an endpoint picker (UX-CONN-02): "None", "All devices", a mapped endpoint that is
// missing as
// "<name> (not connected)", the endpoints of the direction by name, the app's own virtual port
// last as "MidiSurface (this app)".
struct PortChoice {
    std::optional<routing::EndpointRef> ref;  // nullopt: None
    std::string label;
    bool selected = false;
    friend bool operator==(const PortChoice&, const PortChoice&) = default;
};
[[nodiscard]] std::vector<PortChoice>
portChoices(const std::vector<routing::EndpointInfo>& endpoints, routing::Direction direction,
            const std::optional<routing::EndpointRef>& selected);

// Autosave indicator (UX-NOTE-09).
struct SaveState {
    const char* text;
    const char* colourToken;
};
[[nodiscard]] SaveState saveState(bool unsaved, bool failing);

}  // namespace ms::presentation
