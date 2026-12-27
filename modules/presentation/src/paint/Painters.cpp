#include "ms/presentation/paint/Painters.h"

#include "ms/application/Scenes.h"
#include "ms/control_engine/Repeat.h"
#include "ms/controls/NoteGeometry.h"
#include "ms/controls/SceneGeometry.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <numbers>
#include <optional>
#include <string>

namespace ms::presentation {

namespace {

using design::Rgba;
using foundation::Point;
using foundation::Rect;

// ---------------------------------------------------------------- helpers

Rgba col(const StaticPaintInput& s, std::string_view token) { return s.theme->colour(token); }
float num(const StaticPaintInput& s, std::string_view token) { return s.theme->number(token); }

float toRadians(float degrees) { return degrees * std::numbers::pi_v<float> / 180.F; }

// a at t = 0, b at t = 1 (DESIGN_SYSTEM.md §11.0), per channel, half away from zero.
Rgba mix(Rgba a, Rgba b, float t) {
    const auto ch = [t](std::uint8_t x, std::uint8_t y) {
        return static_cast<std::uint8_t>(
            std::lround((static_cast<float>(x) * (1.F - t)) + (static_cast<float>(y) * t)));
    };
    return Rgba{ch(a.r, b.r), ch(a.g, b.g), ch(a.b, b.b), ch(a.a, b.a)};
}

std::size_t glyphCount(const std::string& s) {
    std::size_t n = 0;
    for (const char c : s) {
        n += (static_cast<unsigned char>(c) & 0xC0U) != 0x80U ? 1 : 0;
    }
    return n;
}

// ponytail: the painter has no font metrics; a glyph is taken as 0.55 of the font size wide.
// Exact truncation would need the renderer, upgrade then.
std::string truncate(const std::string& text, float maxWidth, float fontSize) {
    const auto fit = static_cast<std::size_t>(std::max(0.F, maxWidth / (fontSize * 0.55F)));
    if (glyphCount(text) <= fit) {
        return text;
    }
    if (fit == 0) {
        return {};
    }
    std::string out;
    std::size_t n = 0;
    for (const char c : text) {
        if ((static_cast<unsigned char>(c) & 0xC0U) != 0x80U) {
            if (n == fit - 1) {
                break;
            }
            ++n;
        }
        out += c;
    }
    return out + "\xE2\x80\xA6";
}

void textRun(DrawList& out, Rect rect, const std::string& text, FontSpec font, Rgba colour,
             TextAlign align) {
    out.commands.emplace_back(
        draw::Text{rect, truncate(text, rect.width, font.size), font, colour, align});
}

float labelRow(const StaticPaintInput& s) {
    return num(s, s.labelFont.size >= 13.F ? "component.control.labelRowHeightLarge"
                                           : "component.control.labelRowHeight");
}

// DESIGN_SYSTEM.md §11.0: only when the label is non-empty and the frame is tall enough.
// ponytail: "tall enough" taken as 32 pt of body above the row.
bool labelShown(const StaticPaintInput& s) {
    return !s.label.empty() && s.size.height - labelRow(s) >= 32.F;
}

// §9.3, in the top-right corner of `body`.
void feedbackTick(const DynamicPaintInput& d, const Rect& body, DrawList& out) {
    if (d.state != ControlVisualState::feedback) {
        return;
    }
    const auto& s = *d.control;
    const float dia = num(s, "component.control.feedbackTickDiameter");
    const float inset = num(s, "component.control.feedbackTickInset");
    out.commands.emplace_back(draw::Ellipse{{body.right() - inset - dia, body.y + inset, dia, dia},
                                            Fill{col(s, "color.state.feedback")}});
}

Point onArc(Point centre, float radius, float angle) {
    return {centre.x + (radius * std::sin(angle)), centre.y - (radius * std::cos(angle))};
}

Rect circle(Point centre, float diameter) {
    return {centre.x - (diameter / 2), centre.y - (diameter / 2), diameter, diameter};
}

// Printed legend (DESIGN_SYSTEM.md §6.4): caps; the scene gives the label font its caps tracking.
std::string caps(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return text;
}

// Value text colour: tertiary at rest, primary while touched (§11.0, value hierarchy).
Rgba valueInk(const DynamicPaintInput& d) {
    return col(*d.control, d.state == ControlVisualState::touched ? "color.text.primary"
                                                                  : "color.text.tertiary");
}

// ------------------------------------------------------------------- knob

struct KnobGeometry {
    Rect dialRect;
    Point centre;
    float dial = 0;
    float arcWidth = 0;
    float arcRadius = 0;
    float discRadius = 0;
};

// Legend row on top (with a label), value row below (always kept), the dial between them.
KnobGeometry knobGeometry(const StaticPaintInput& s) {
    const float top = labelShown(s) ? labelRow(s) : 0.F;
    const float bodyHeight = s.size.height - top - num(s, "component.knob.valueRowHeight");
    KnobGeometry g;
    g.dial = std::max(0.F, std::min(s.size.width, bodyHeight));
    g.dialRect = {(s.size.width - g.dial) / 2, top + ((bodyHeight - g.dial) / 2), g.dial, g.dial};
    g.centre = {g.dialRect.x + (g.dial / 2), g.dialRect.y + (g.dial / 2)};
    g.arcWidth = std::clamp(num(s, "component.knob.arcWidthRatio") * g.dial,
                            num(s, "stroke.arc.min"), num(s, "stroke.arc.max"));
    g.arcRadius = (g.dial - g.arcWidth) / 2;
    g.discRadius = std::max(0.F, (g.dial / 2) - g.arcWidth - num(s, "component.knob.bodyGap"));
    return g;
}

float knobStart(const StaticPaintInput& s) {
    return -toRadians(num(s, "component.knob.sweepDegrees") / 2);
}

void knobStatic(const StaticPaintInput& s, DrawList& out) {
    const auto g = knobGeometry(s);
    out.commands.emplace_back(draw::Arc{g.centre, g.arcRadius, knobStart(s), -knobStart(s),
                                        Stroke{col(s, "color.control.track"), g.arcWidth}});
    const Rect disc = circle(g.centre, 2 * g.discRadius);
    out.commands.emplace_back(draw::Ellipse{disc, Fill{col(s, "color.surface.raised")}});
    const float bw = num(s, "stroke.hairline");
    out.commands.emplace_back(
        draw::Ellipse{disc.inset(bw / 2), Stroke{col(s, "color.border.default"), bw}});
    if (labelShown(s)) {
        textRun(out, {0, 0, s.size.width, labelRow(s)}, caps(s.label), s.labelFont,
                col(s, "color.text.primary"), TextAlign::center);
    }
}

void knobDynamic(const DynamicPaintInput& d, DrawList& out) {
    const auto& s = *d.control;
    const auto g = knobGeometry(s);
    const bool touched = d.state == ControlVisualState::touched;
    const float pos = std::clamp(d.position[0], 0.F, 1.F);
    const float start = knobStart(s);
    const float end = start + (-2 * start * pos);
    // Bipolar (fillOrigin center): the arc runs from 12 o'clock to the pointer, either way.
    const float from = s.fillCentre ? 0.F : start;
    if (end != from) {
        out.commands.emplace_back(
            draw::Arc{g.centre, g.arcRadius, std::min(from, end), std::max(from, end),
                      Stroke{touched ? s.slot.bright : s.slot.base, g.arcWidth}});
    }
    if (s.fillCentre) {  // the detent: "centred" reads with nothing lit
        out.commands.emplace_back(
            draw::Line{onArc(g.centre, g.arcRadius - g.arcWidth, 0), onArc(g.centre, g.dial / 2, 0),
                       Stroke{col(s, "color.text.primary"), num(s, "component.knob.detentWidth")}});
    }
    out.commands.emplace_back(
        draw::Line{onArc(g.centre, g.discRadius * num(s, "component.knob.pointerInnerRatio"), end),
                   onArc(g.centre, g.discRadius * num(s, "component.knob.pointerOuterRatio"), end),
                   Stroke{col(s, "color.text.primary"), num(s, "component.knob.pointerWidth")}});
    if (!d.valueText.empty()) {
        const float row = num(s, "component.knob.valueRowHeight");
        textRun(out, {0, g.dialRect.bottom(), s.size.width, row}, d.valueText, s.valueFont,
                valueInk(d), TextAlign::center);
    }
    feedbackTick(d, g.dialRect, out);
}

// ---------------------------------------------- fader (variant cap, §11.3)

struct FaderGeometry {
    bool vertical = true;
    Rect slot;      // the track the cap runs along
    float lo = 0;   // travel start along the axis (cap centre at 0): bottom or left
    float len = 0;  // travel length
};

// Vertical: value row on top, label row at the bottom, the slot centred between them and inset
// half a cap at each end. Horizontal: label and value in the top row, the slot centred below.
FaderGeometry faderGeometry(const StaticPaintInput& s) {
    FaderGeometry g;
    g.vertical = s.anatomy != "horizontal";
    const float row = num(s, "component.fader.valueRowHeight");
    const float track = num(s, "component.fader.capTrackWidth");
    const float half = num(s, "component.fader.capHeight") / 2;
    if (g.vertical) {
        const float top = row + half;
        const float bottom = s.size.height - labelRow(s) - half;
        g.len = std::max(0.F, bottom - top);
        g.slot = {(s.size.width - track) / 2, top, track, g.len};
        g.lo = top + g.len;
    } else {
        g.len = std::max(0.F, s.size.width - (2 * half));
        g.slot = {half, row + ((s.size.height - row - track) / 2), g.len, track};
        g.lo = half;
    }
    return g;
}

// Position along the axis of value t (0-1): y from the bottom when vertical, x from the left.
float faderAt(const FaderGeometry& g, float t) {
    return g.vertical ? g.lo - (t * g.len) : g.lo + (t * g.len);
}

void faderStatic(const StaticPaintInput& s, DrawList& out) {
    const auto g = faderGeometry(s);
    out.commands.emplace_back(
        draw::RoundedRectangle{g.slot, num(s, "radius.sm"), Fill{col(s, "color.control.track")}});
    // Printed scale: tickCount ticks along the travel, beside (vertical) or above the slot; the
    // centre tick of a bipolar fader is twice as long, thicker and lighter.
    const int ticks =
        s.stepTicks >= 2 ? s.stepTicks : static_cast<int>(num(s, "component.fader.tickCount"));
    const float tick = num(s, "component.fader.tickLength");
    const float gap = num(s, "component.fader.tickGap");
    for (int i = 0; i < ticks; ++i) {
        const float t = ticks > 1 ? static_cast<float>(i) / static_cast<float>(ticks - 1) : 0.F;
        const bool centre = s.fillCentre && 2 * i == ticks - 1;
        const float length = centre ? 2 * tick : tick;
        const Stroke ink = centre
                               ? Stroke{col(s, "color.text.secondary"), num(s, "stroke.emphasis")}
                               : Stroke{col(s, "color.control.tick"), num(s, "stroke.hairline")};
        const float at = faderAt(g, t);
        if (g.vertical) {
            const float x = g.slot.x - gap;
            out.commands.emplace_back(draw::Line{{x - length, at}, {x, at}, ink});
        } else {
            const float y = g.slot.y - gap;
            out.commands.emplace_back(draw::Line{{at, y - length}, {at, y}, ink});
        }
    }
    if (s.label.empty()) {
        return;
    }
    if (g.vertical) {
        const float row = labelRow(s);
        textRun(out, {0, s.size.height - row, s.size.width, row}, caps(s.label), s.labelFont,
                col(s, "color.text.primary"), TextAlign::center);
    } else {
        textRun(out, {0, 0, s.size.width / 2, num(s, "component.fader.valueRowHeight")},
                caps(s.label), s.labelFont, col(s, "color.text.primary"), TextAlign::left);
    }
}

void faderDynamic(const DynamicPaintInput& d, DrawList& out) {
    const auto& s = *d.control;
    const auto g = faderGeometry(s);
    const bool touched = d.state == ControlVisualState::touched;
    const float at = faderAt(g, std::clamp(d.position[0], 0.F, 1.F));
    const float from = faderAt(g, s.fillCentre ? 0.5F : 0.F);
    const float fillW = num(s, "component.fader.capFillWidth");
    const float radius = num(s, "radius.sm");
    const float fillLen = std::abs(at - from);
    const Fill lamp{touched ? s.slot.bright : s.slot.base};
    const float capW = num(s, "component.fader.capWidth");
    const float capH = num(s, "component.fader.capHeight");
    const float bw = num(s, "component.fader.capBorderWidth");
    const float lineW = num(s, "component.fader.capLineThickness");
    const float lineInset = num(s, "component.fader.capLineInset");
    const Stroke detent{col(s, "color.text.primary"), num(s, "component.knob.detentWidth")};
    Rect cap;
    Rect capLine;
    if (g.vertical) {
        const float cx = g.slot.x + (g.slot.width / 2);
        if (fillLen > 0) {
            out.commands.emplace_back(draw::RoundedRectangle{
                {cx - (fillW / 2), std::min(at, from), fillW, fillLen}, radius, lamp});
        }
        if (s.fillCentre) {
            out.commands.emplace_back(
                draw::Line{{cx - (capH / 2), from}, {cx + (capH / 2), from}, detent});
        }
        cap = {cx - (capW / 2), at - (capH / 2), capW, capH};
        capLine = {cap.x + lineInset, at - (lineW / 2), capW - (2 * lineInset), lineW};
    } else {
        const float cy = g.slot.y + (g.slot.height / 2);
        if (fillLen > 0) {
            out.commands.emplace_back(draw::RoundedRectangle{
                {std::min(at, from), cy - (fillW / 2), fillLen, fillW}, radius, lamp});
        }
        if (s.fillCentre) {
            out.commands.emplace_back(
                draw::Line{{from, cy - (capH / 2)}, {from, cy + (capH / 2)}, detent});
        }
        cap = {at - (capH / 2), cy - (capW / 2), capH, capW};
        capLine = {at - (lineW / 2), cap.y + lineInset, lineW, capW - (2 * lineInset)};
    }
    out.commands.emplace_back(
        draw::RoundedRectangle{cap, radius, Fill{col(s, "color.control.cap")}});
    out.commands.emplace_back(draw::RoundedRectangle{
        cap.inset(bw / 2), radius,
        Stroke{col(s, touched ? "color.text.primary" : "color.border.control"), bw}});
    out.commands.emplace_back(draw::Rectangle{capLine, Fill{s.slot.base}});
    if (!d.valueText.empty()) {
        const float row = num(s, "component.fader.valueRowHeight");
        if (g.vertical) {
            textRun(out, {0, 0, s.size.width, row}, d.valueText, s.valueFont, valueInk(d),
                    TextAlign::center);
        } else {
            textRun(out, {s.size.width / 2, 0, s.size.width / 2, row}, d.valueText, s.valueFont,
                    valueInk(d), TextAlign::right);
        }
    }
    feedbackTick(d, {0, 0, s.size.width, s.size.height}, out);
}

// ----------------------------------------------------------------- button

void buttonStatic(const StaticPaintInput& /*s*/, DrawList& /*out*/) {}

// Off: graphite body, printed border and an unlit lamp strip in the slot's dim. Lit (press or DAW
// feedback): body base, strip bright, ink onColor. Held by a finger: lit plus an ivory ring
// heldRingOffset outside the body, so your own hold reads apart from the DAW's state (§11.4).
void buttonDynamic(const DynamicPaintInput& d, DrawList& out) {
    const auto& s = *d.control;
    const float h = std::clamp(d.pressHighlight, 0.F, 1.F);
    const float radius = num(s, "radius.md");
    const Rect body{0, 0, s.size.width, s.size.height};
    if (d.state == ControlVisualState::touched) {  // outside the frame (SurfaceScene::bleed)
        const float ring = num(s, "component.button.heldRingWidth");
        const float offset = num(s, "component.button.heldRingOffset");
        out.commands.emplace_back(
            draw::RoundedRectangle{body.inset(-(offset + (ring / 2))), radius + offset + (ring / 2),
                                   Stroke{col(s, "color.text.primary"), ring}});
    }
    out.commands.emplace_back(draw::RoundedRectangle{
        body, radius, Fill{mix(col(s, "color.surface.raised"), s.slot.base, h)}});
    if (h < 1.F) {
        const float bw = num(s, "component.button.borderWidth");
        out.commands.emplace_back(draw::RoundedRectangle{
            body.inset(bw / 2), radius - (bw / 2), Stroke{col(s, "color.border.default"), bw}});
    }
    const float inset = num(s, "component.button.labelInset");
    const float lampInset = num(s, "component.button.lampInset");
    const float lampH = num(s, "component.button.lampHeight");
    out.commands.emplace_back(draw::RoundedRectangle{
        {body.x + inset, body.y + lampInset, std::max(0.F, body.width - (2 * inset)), lampH},
        num(s, "stroke.hairline"),
        Fill{mix(s.slot.dim, s.slot.bright, h)}});
    if (!s.label.empty()) {
        textRun(out, {body.x + inset, body.y, body.width - (2 * inset), body.height}, caps(s.label),
                s.labelFont,
                h >= num(s, "component.button.labelInvertAt") ? s.slot.onColor
                                                              : col(s, "color.text.primary"),
                TextAlign::center);
    }
    feedbackTick(d, body, out);
}

// ----------------------------------------------------------------- xyPad

bool xyAxes(const StaticPaintInput& s) { return !s.axisX.empty() || !s.axisY.empty(); }

// The field above the bottom row, which holds the label (centred) and the axis legends.
Rect xyField(const StaticPaintInput& s) {
    return {0, 0, s.size.width, s.size.height - (labelShown(s) || xyAxes(s) ? labelRow(s) : 0.F)};
}

// A recessed well with printed dots at the grid crossings (§11.5).
void xyStatic(const StaticPaintInput& s, DrawList& out) {
    const Rect f = xyField(s);
    const float radius = num(s, "radius.md");
    out.commands.emplace_back(
        draw::RoundedRectangle{f, radius, Fill{col(s, "color.surface.sunken")}});
    const float bw = num(s, "component.xyPad.borderWidth");
    out.commands.emplace_back(draw::RoundedRectangle{f.inset(bw / 2), radius - (bw / 2),
                                                     Stroke{col(s, "color.border.default"), bw}});
    const int parts = static_cast<int>(num(s, "component.xyPad.gridDivisions"));
    const float dot = num(s, "component.xyPad.gridDot");
    for (int i = 1; i < parts; ++i) {
        for (int j = 1; j < parts; ++j) {
            const float tx = static_cast<float>(i) / static_cast<float>(parts);
            const float ty = static_cast<float>(j) / static_cast<float>(parts);
            out.commands.emplace_back(draw::Rectangle{
                {f.x + (tx * f.width) - (dot / 2), f.y + (ty * f.height) - (dot / 2), dot, dot},
                Fill{col(s, "color.text.tertiary")}});
        }
    }
    const float row = labelRow(s);
    const Rect bottom{0, s.size.height - row, s.size.width, row};
    if (labelShown(s)) {
        textRun(out, bottom, caps(s.label), s.labelFont, col(s, "color.text.primary"),
                TextAlign::center);
    }
    if (xyAxes(s)) {
        const FontSpec font{num(s, "type.size.2xs"), FontWeight::medium, FontFamily::value, 0};
        const Rect half{0, bottom.y, s.size.width / 2, row};
        textRun(out, half, s.axisX, font, col(s, "color.text.tertiary"), TextAlign::left);
        textRun(out, {half.right(), bottom.y, half.width, row}, s.axisY, font,
                col(s, "color.text.tertiary"), TextAlign::right);
    }
}

void xyDynamic(const DynamicPaintInput& d, DrawList& out) {
    const auto& s = *d.control;
    const Rect f = xyField(s);
    const bool touched = d.state == ControlVisualState::touched;
    const Point puck{f.x + (std::clamp(d.position[0], 0.F, 1.F) * f.width),
                     f.y + ((1.F - std::clamp(d.position[1], 0.F, 1.F)) * f.height)};
    Rgba cross = s.slot.base;
    if (!touched) {
        cross.a = static_cast<std::uint8_t>(
            std::lround(num(s, "component.xyPad.crosshairAlpha") * 255.F));
    }
    const Stroke line{cross, num(s, "component.xyPad.crosshairWidth")};
    out.commands.emplace_back(draw::Line{{f.x, puck.y}, {f.right(), puck.y}, line});
    out.commands.emplace_back(draw::Line{{puck.x, f.y}, {puck.x, f.bottom()}, line});
    // Puck: a hollow ring (ivory while touched) around a solid core.
    const float ring = num(s, "component.xyPad.puckRingWidth");
    out.commands.emplace_back(
        draw::Ellipse{circle(puck, num(s, "component.xyPad.puckDiameter")).inset(ring / 2),
                      Stroke{touched ? col(s, "color.text.primary") : s.slot.base, ring}});
    out.commands.emplace_back(
        draw::Ellipse{circle(puck, num(s, "component.xyPad.puckCoreDiameter")), Fill{s.slot.base}});
    if (!d.valueText.empty()) {
        const float inset = num(s, "component.xyPad.readoutInset");
        const FontSpec font{s.labelFont.size, FontWeight::medium, FontFamily::value, 0};
        textRun(out, {f.x + inset, f.y + inset, f.width - (2 * inset), font.size * 1.5F},
                d.valueText, font, col(s, "color.text.secondary"), TextAlign::left);
    }
    feedbackTick(d, f, out);
}

// ---------------------------------------------------------------- drumPad

void padStatic(const StaticPaintInput& /*s*/, DrawList& /*out*/) {}

void padDynamic(const DynamicPaintInput& d, DrawList& out) {
    const auto& s = *d.control;
    const float level = std::clamp(d.padLevel, 0.F, 1.F);
    const float vel = std::clamp(d.position[0], 0.F, 1.F);
    const float hitMin = num(s, "component.drumPad.hitLevelMin");
    const Rect body{0, 0, s.size.width, s.size.height};
    out.commands.emplace_back(draw::RoundedRectangle{
        body, num(s, "radius.md"),
        Fill{mix(s.slot.dim, s.slot.bright, (hitMin + ((1.F - hitMin) * vel)) * level)}});
    const Rgba text = level >= num(s, "component.drumPad.labelInvertAt")
                          ? s.slot.onColor
                          : col(s, "color.text.primary");
    if (!s.label.empty()) {
        const float inset = num(s, "component.drumPad.labelInset");
        textRun(out, {inset, inset, s.size.width - (2 * inset), labelRow(s)}, caps(s.label),
                s.labelFont, text, TextAlign::left);
    }
    if (!d.valueText.empty()) {
        const float inset = num(s, "component.drumPad.valueInset");
        const float row = labelRow(s);
        textRun(out, {inset, s.size.height - inset - row, s.size.width - (2 * inset), row},
                d.valueText, s.valueFont, text, TextAlign::right);
    }
    feedbackTick(d, body, out);
}

// ------------------------------------------------- keyboard (§11.7), padGrid

bool sounding(const DynamicPaintInput& d, int note) {
    return note >= 0 && note < 128 && d.notes.test(static_cast<std::size_t>(note));
}

// Note names and the octave row are numbers: the value face, 2xs.
FontSpec noteFont(const StaticPaintInput& s) {
    return {num(s, "type.size.2xs"), FontWeight::medium, FontFamily::value, 0};
}

void octaveButton(const DynamicPaintInput& d, Rect r, const char* glyph, bool enabled,
                  DrawList& out, bool lit = false, std::optional<Rgba> fill = std::nullopt) {
    const auto& s = *d.control;
    const Rect body = r.inset(num(s, "space.half"));
    out.commands.emplace_back(draw::RoundedRectangle{
        body, num(s, "radius.md"),
        Fill{fill ? *fill : (lit ? s.slot.base : col(s, "color.surface.raised"))}});
    const float bw = num(s, "component.button.borderWidth");
    out.commands.emplace_back(draw::RoundedRectangle{body.inset(bw / 2),
                                                     num(s, "radius.md") - (bw / 2),
                                                     Stroke{col(s, "color.border.default"), bw}});
    textRun(out, body, glyph, s.valueFont,
            col(s, lit       ? "color.text.onColor"
                   : enabled ? "color.text.primary"
                             : "color.text.disabled"),
            TextAlign::center);
}

void keyboardDynamic(const DynamicPaintInput& d, DrawList& out) {
    const auto& s = *d.control;
    const auto layout = controls::keyboardLayout(s.size);
    const int shift = 12 * d.octave;
    octaveButton(d, layout.octaveDown, "\xE2\x88\x92", s.lowNote + shift - 12 >= 0, out);
    octaveButton(d, layout.octaveUp, "+", s.highNote + shift + 12 <= 127, out);
    octaveButton(d, layout.arp, "ARP", true, out, d.arp);
    octaveButton(d, layout.more, "\xE2\x80\xA6", true, out, d.more);
    octaveButton(d, layout.hold, "HOLD", true, out, d.hold);
    textRun(out, layout.readout, controls::noteName(s.lowNote + shift), s.valueFont,
            col(s, "color.text.primary"), TextAlign::center);

    const float gap = num(s, "component.keyboard.keyGap");
    const float barH = num(s, "component.keyboard.pressedBarHeight");
    const float barInset = num(s, "component.keyboard.pressedBarInset");
    const float radius = num(s, "radius.sm");
    const FontSpec keyFont = noteFont(s);
    for (const auto& key : controls::keyboardKeys(layout.keys, s.lowNote, s.highNote)) {
        const int note = key.note + shift;
        const bool on = sounding(d, note);
        Rect r = key.rect;
        if (!key.black) {
            r = {r.x + (gap / 2), r.y, std::max(0.F, r.width - gap), r.height};
        }
        const Rgba idle = col(s, key.black ? "color.control.keyBlack" : "color.control.keyWhite");
        out.commands.emplace_back(draw::RoundedRectangle{r, radius, Fill{on ? s.slot.base : idle}});
        if (on) {  // the non-hue cue
            out.commands.emplace_back(
                draw::Rectangle{{r.x + barInset, r.bottom() - barInset - barH,
                                 std::max(0.F, r.width - (2 * barInset)), barH},
                                Fill{col(s, "color.text.onColor")}});
        }
        if (!key.black && note % 12 == 0) {
            const float row = keyFont.size * 1.5F;
            textRun(out, {r.x, r.bottom() - barInset - barH - row, r.width, row},
                    controls::noteName(note), keyFont, col(s, "color.text.onKey"),
                    TextAlign::center);
        }
    }
}

// Sixteen pads (§11.7a): dim body, bright while sounding; note name bottom-left in the value face.
void padGridDynamic(const DynamicPaintInput& d, DrawList& out) {
    const auto& s = *d.control;
    const float gap = num(s, "component.padGrid.gap");
    const float inset = num(s, "component.padGrid.labelInset");
    const float radius = num(s, "radius.md");
    const FontSpec font = noteFont(s);
    const float row = font.size * 1.5F;
    // The bank row: − and + , the readout of the visible range (one bank is 16 notes).
    const auto layout = controls::padGridLayout(s.size);
    const int first = s.lowNote + (controls::kPadCount * d.octave);
    octaveButton(d, layout.octaveDown, "\xE2\x88\x92", first - controls::kPadCount >= 0, out);
    octaveButton(d, layout.octaveUp, "+", first + (2 * controls::kPadCount) - 1 <= 127, out);
    octaveButton(d, layout.repeat, "RPT", true, out, d.repeat);
    // The rate strip: every rate visible, fastest on top; the current one lit (stronger while the
    // repeat runs, either latched or by a finger on the strip).
    for (std::size_t rate = 0; rate < control_engine::kRepeatRates.size(); ++rate) {
        const bool current = rate == d.rate;
        octaveButton(d, controls::rateRect(s.size, static_cast<int>(rate)),
                     control_engine::kRepeatRates.at(rate).label, true, out, current && d.repeating,
                     current && !d.repeating ? std::optional{s.slot.dim} : std::nullopt);
    }
    if (d.synced) {  // the grid follows the MIDI clock: the feedback tick dot on the RPT cell
        const Rect body = layout.repeat.inset(num(s, "space.half"));
        const float dia = num(s, "component.control.feedbackTickDiameter");
        const float tickInset = num(s, "component.control.feedbackTickInset");
        out.commands.emplace_back(
            draw::Ellipse{{body.right() - tickInset - dia, body.y + tickInset, dia, dia},
                          Fill{col(s, "color.state.feedback")}});
    }
    textRun(out, layout.readout,
            controls::noteName(first) + "\xE2\x80\x93" +
                controls::noteName(first + controls::kPadCount - 1),
            s.valueFont, col(s, "color.text.primary"), TextAlign::center);
    for (int pad = 0; pad < controls::kPadCount; ++pad) {
        const Rect r = controls::padRect(s.size, pad).inset(gap / 2);
        const int note = first + pad;
        const bool on = sounding(d, note);
        out.commands.emplace_back(
            draw::RoundedRectangle{r, radius, Fill{on ? s.slot.bright : s.slot.dim}});
        textRun(out,
                {r.x + inset, r.bottom() - inset - row, std::max(0.F, r.width - (2 * inset)), row},
                controls::noteName(note), font, on ? s.slot.onColor : col(s, "color.text.primary"),
                TextAlign::left);
    }
}

// ------------------------------------------------------- sceneMorph (§11.7c)

// The slot row: each slot shows its letter; a stored slot has a dim body, an empty one is plain,
// the selected one (the scene being edited) carries a ring. The slots at the left and right end
// of the crossfader are tagged "L" and "R" (a letter, not only a hue; arrows may be missing in the
// font). Below: the picker of the left scene, the track, the picker of the right scene.
void sceneMorphStatic(const StaticPaintInput& s, DrawList& out) {
    const float inset = num(s, "component.sceneMorph.tagInset");
    const auto stored = [&](int k) { return k >= 1 && (s.filledSlots & (1U << (k - 1))) != 0; };
    for (int k = 1; k <= s.slots; ++k) {
        const bool filled = stored(k);
        const Rect cell =
            controls::sceneSlotRect(s.size, s.slots, k - 1).inset(num(s, "space.half"));
        out.commands.emplace_back(draw::RoundedRectangle{
            cell, num(s, "radius.md"), Fill{filled ? s.slot.dim : col(s, "color.surface.raised")}});
        if (k == s.selected) {
            const float bw = num(s, "component.button.heldRingWidth");
            out.commands.emplace_back(draw::RoundedRectangle{
                cell.inset(bw / 2), num(s, "radius.md"), Stroke{s.slot.base, bw}});
        }
        const Rgba ink = col(s, filled ? "color.text.primary" : "color.text.disabled");
        textRun(out, cell, std::string(1, application::sceneLetter(k)), s.valueFont, ink,
                TextAlign::center);
        const std::string tag = std::string{k == s.sceneA ? "L" : ""} + (k == s.sceneB ? "R" : "");
        if (!tag.empty()) {
            textRun(out,
                    {cell.x + inset, cell.y + inset, std::max(0.F, cell.width - (2 * inset)),
                     s.valueFont.size * 1.5F},
                    tag, noteFont(s), ink, TextAlign::left);
        }
    }
    const auto layout = controls::sceneMorphLayout(s.size);
    const float h = num(s, "component.sceneMorph.trackHeight");
    const Rect track = layout.track;
    out.commands.emplace_back(
        draw::RoundedRectangle{{track.x, track.y + ((track.height - h) / 2), track.width, h},
                               num(s, "radius.sm"),
                               Fill{col(s, "color.control.track")}});
    const auto letter = [&](int k) {
        return stored(k) ? std::string(1, application::sceneLetter(k)) : "\xE2\x80\x93";
    };
    // The pickers are cells like an empty slot, with a border: buttons, not static labels.
    const float bw = num(s, "component.fader.capBorderWidth");
    for (const auto& [end, k] :
         {std::pair{layout.endLeft, s.sceneA}, {layout.endRight, s.sceneB}}) {
        const Rect cell = end.inset(num(s, "space.half"));
        out.commands.emplace_back(draw::RoundedRectangle{cell, num(s, "radius.md"),
                                                         Fill{col(s, "color.surface.raised")}});
        out.commands.emplace_back(draw::RoundedRectangle{
            cell.inset(bw / 2), num(s, "radius.md"), Stroke{col(s, "color.border.control"), bw}});
        textRun(out, cell, letter(k), s.valueFont, col(s, "color.text.primary"), TextAlign::center);
    }
}

void sceneMorphDynamic(const DynamicPaintInput& d, DrawList& out) {
    const auto& s = *d.control;
    const Rect track = controls::sceneMorphLayout(s.size).crossfader;  // the thumb's travel
    const float w = num(s, "component.sceneMorph.thumbWidth");
    const float h = num(s, "component.sceneMorph.thumbHeight");
    const float at = track.x + (std::clamp(d.position[0], 0.F, 1.F) * track.width);
    const Rect thumb{at - (w / 2), track.y + ((track.height - h) / 2), w, h};
    const float bw = num(s, "component.fader.capBorderWidth");
    const bool touched = d.state == ControlVisualState::touched;
    out.commands.emplace_back(
        draw::RoundedRectangle{thumb, num(s, "radius.sm"), Fill{col(s, "color.control.cap")}});
    out.commands.emplace_back(draw::RoundedRectangle{
        thumb.inset(bw / 2), num(s, "radius.sm"),
        Stroke{col(s, touched ? "color.text.primary" : "color.border.control"), bw}});
}

// ------------------------------------------------------------ label, group

void labelStatic(const StaticPaintInput& s, DrawList& out) {
    if (!s.label.empty()) {
        // Multi-line text is wrapped and truncated by the renderer (no font metrics here).
        out.commands.emplace_back(draw::Text{
            {0, 0, s.size.width, s.size.height}, s.label, s.labelFont, s.textColour, s.align});
    }
}

// Variant `ruled` (default): a printed legend and a hairline rule along the title row, no box.
// Variant `filled`: the chrome-coloured box with a subtle outline and the title inside.
void groupStatic(const StaticPaintInput& s, DrawList& out) {
    const Rect body{0, 0, s.size.width, s.size.height};
    const float rowH = std::min(num(s, "component.group.titleRowHeight"), s.size.height);
    if (s.variant != "filled") {
        draw::Text legend{{0, 0, s.size.width, rowH},
                          caps(s.label),
                          s.labelFont,
                          col(s, "color.text.secondary"),
                          TextAlign::left};
        legend.rule = Stroke{col(s, "color.border.default"), num(s, "component.group.ruleWidth")};
        legend.ruleGap = s.label.empty() ? 0.F : num(s, "component.group.ruleGap");
        out.commands.emplace_back(std::move(legend));
        return;
    }
    const float radius = num(s, "radius.lg");
    out.commands.emplace_back(
        draw::RoundedRectangle{body, radius, Fill{col(s, "color.surface.chrome")}});
    const float bw = num(s, "component.group.borderWidth");
    out.commands.emplace_back(draw::RoundedRectangle{body.inset(bw / 2), radius - (bw / 2),
                                                     Stroke{col(s, "color.border.subtle"), bw}});
    if (!s.label.empty()) {
        const float inset = num(s, "component.group.titleInset");
        textRun(out, {inset, 0, s.size.width - (2 * inset), rowH}, caps(s.label), s.labelFont,
                col(s, "color.text.secondary"), TextAlign::left);
    }
}

void keyboardStatic(const StaticPaintInput& /*s*/, DrawList& /*out*/) {}
void padGridStatic(const StaticPaintInput& /*s*/, DrawList& /*out*/) {}

}  // namespace

void registerBuiltinPainters(PainterRegistry& registry) {
    registry.add("knob", {&knobStatic, &knobDynamic, ""});
    registry.add("fader", {&faderStatic, &faderDynamic, "orientation"});
    registry.add("button", {&buttonStatic, &buttonDynamic, "behavior"});
    registry.add("xyPad", {&xyStatic, &xyDynamic, ""});
    registry.add("drumPad", {&padStatic, &padDynamic, ""});
    registry.add("label", {&labelStatic, nullptr, ""});
    registry.add("group", {&groupStatic, nullptr, ""});
    registry.add("sceneMorph", {&sceneMorphStatic, &sceneMorphDynamic, ""});
    registry.add("keyboard", {&keyboardStatic, &keyboardDynamic, ""});
    registry.add("padGrid", {&padGridStatic, &padGridDynamic, ""});
}

std::string formatValue(double position, double displayMin, double displayMax, int decimals,
                        std::string_view unit) {
    decimals = std::clamp(decimals, 0, 4);
    const double value = displayMin + (std::clamp(position, 0.0, 1.0) * (displayMax - displayMin));
    const double scale = std::pow(10.0, decimals);
    double rounded = std::round(value * scale) / scale;  // half away from zero
    if (rounded == 0.0) {
        rounded = 0.0;  // no "-0"
    }
    std::array<char, 48> buf{};
    // Floating-point std::to_chars is unavailable at the macOS 12 / iOS 16 deployment target;
    // snprintf into a bounded buffer is used.
    // NOLINTNEXTLINE(cert-err33-c,cppcoreguidelines-pro-type-vararg): reason above
    std::snprintf(buf.data(), buf.size(), "%.*f", decimals, rounded);
    std::string text = buf.data();
    if (text.size() > 12) {
        text.resize(12);
        return text;
    }
    if (!unit.empty() && text.size() + 1 + unit.size() <= 12) {
        text += ' ';
        text += unit;
    }
    return text;
}

// A value text that does not fit loses its unit before it is cut: "-inf dB" -> "-inf",
// "2.5 kHz" -> "2.5k", "1.5 s" stays; the other units are dropped.
std::string fitValue(const std::string& text, float maxWidth, float fontSize) {
    const auto fit = static_cast<std::size_t>(std::max(0.F, maxWidth / (fontSize * 0.55F)));
    if (glyphCount(text) <= fit) {
        return text;
    }
    const auto space = text.rfind(' ');
    if (space == std::string::npos) {
        return text;
    }
    const auto unit = text.substr(space + 1);
    if (unit == "kHz") {
        return text.substr(0, space) + "k";
    }
    return unit == "s" ? text : text.substr(0, space);
}

}  // namespace ms::presentation
