#pragma once

#include "ms/design/Theme.h"
#include "ms/presentation/paint/DrawList.h"
#include "ms/presentation/paint/PaintInputs.h"
#include "ms/presentation/paint/Painters.h"

#include <string>

namespace ms::presentation::testing {

inline const design::ResolvedTheme& theme() {
    static const design::ResolvedTheme t = design::builtinDark();
    return t;
}

// Static input as the scene would build it for a cyan control without special fonts.
inline StaticPaintInput staticInput(float w, float h, std::string label = "Cut",
                                    std::string anatomy = "") {
    StaticPaintInput s;
    s.size = {w, h};
    s.theme = &theme();
    s.slot = theme().slot("palette.cyan");
    s.textColour = theme().colour("color.text.primary");
    s.backdrop = theme().colour("color.surface.base");
    s.label = std::move(label);
    s.labelFont = {12, FontWeight::medium};
    s.valueFont = {15, FontWeight::semibold};
    s.anatomy = std::move(anatomy);
    return s;
}

inline DynamicPaintInput dynamicInput(const StaticPaintInput& s, float pos,
                                      ControlVisualState state, std::string valueText) {
    DynamicPaintInput d;
    d.control = &s;
    d.position = {pos, pos};
    d.state = state;
    d.valueText = std::move(valueText);
    return d;
}

inline std::string paintStatic(const ControlPainter& p, const StaticPaintInput& s) {
    DrawList list;
    p.paintStatic(s, list);
    return toText(list);
}

inline std::string paintDynamic(const ControlPainter& p, const DynamicPaintInput& d) {
    DrawList list;
    if (p.paintDynamic != nullptr) {
        p.paintDynamic(d, list);
    }
    return toText(list);
}

inline const ControlPainter& painter(std::string_view type) {
    static const PainterRegistry reg = [] {
        PainterRegistry r;
        registerBuiltinPainters(r);
        return r;
    }();
    return *reg.find(type);
}

}  // namespace ms::presentation::testing
