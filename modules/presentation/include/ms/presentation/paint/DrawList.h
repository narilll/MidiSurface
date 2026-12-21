#pragma once

#include "ms/design/Theme.h"
#include "ms/foundation/Geometry.h"

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace ms::presentation {

// Drawing commands (ARCHITECTURE.md §7.4) without Path and Icon (fast track: icons are V1).
// Colours and fonts are resolved values; lengths in pt. Plain values; thread: any.

struct Fill {
    design::Rgba colour;
    friend bool operator==(const Fill&, const Fill&) = default;
};
struct Stroke {
    design::Rgba colour;
    float width = 1;
    friend bool operator==(const Stroke&, const Stroke&) = default;
};
using Paint = std::variant<Fill, Stroke>;

enum class FontWeight : std::uint8_t { regular, medium, semibold };
struct FontSpec {
    float size = 0;
    FontWeight weight = FontWeight::regular;
    friend bool operator==(const FontSpec&, const FontSpec&) = default;
};

enum class TextAlign : std::uint8_t { left, center, right };

namespace draw {
struct Rectangle {
    foundation::Rect rect;
    Paint paint;
    friend bool operator==(const Rectangle&, const Rectangle&) = default;
};
struct RoundedRectangle {
    foundation::Rect rect;
    float radius = 0;
    Paint paint;
    friend bool operator==(const RoundedRectangle&, const RoundedRectangle&) = default;
};
struct Ellipse {
    foundation::Rect rect;
    Paint paint;
    friend bool operator==(const Ellipse&, const Ellipse&) = default;
};
// Angles in radians, clockwise from 12 o'clock (as juce::Path::addCentredArc).
struct Arc {
    foundation::Point centre;
    float radius = 0;
    float startRadians = 0;
    float endRadians = 0;
    Stroke stroke;
    friend bool operator==(const Arc&, const Arc&) = default;
};
struct Line {
    foundation::Point from;
    foundation::Point to;
    Stroke stroke;
    friend bool operator==(const Line&, const Line&) = default;
};
struct Text {
    foundation::Rect rect;
    std::string text;
    FontSpec font;
    design::Rgba colour;
    TextAlign align = TextAlign::left;
    friend bool operator==(const Text&, const Text&) = default;
};
}  // namespace draw

using DrawCommand = std::variant<draw::Rectangle, draw::RoundedRectangle, draw::Ellipse, draw::Arc,
                                 draw::Line, draw::Text>;

struct DrawList {
    std::vector<DrawCommand> commands;
    friend bool operator==(const DrawList&, const DrawList&) = default;
};

// One line per command, stable text for snapshot tests (WP-06).
[[nodiscard]] std::string toText(const DrawList& list);

}  // namespace ms::presentation
