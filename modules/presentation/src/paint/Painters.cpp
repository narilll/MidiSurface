#include "ms/presentation/paint/Painters.h"

#include "ms/controls/NoteGeometry.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <numbers>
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

void backdrop(const StaticPaintInput& s, DrawList& out) {
    out.commands.emplace_back(
        draw::Rectangle{{0, 0, s.size.width, s.size.height}, Fill{s.backdrop}});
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

// ------------------------------------------------------------------- knob

struct KnobGeometry {
    Rect dialRect;
    Point centre;
    float dial = 0;
    float arcWidth = 0;
    float arcRadius = 0;
};

KnobGeometry knobGeometry(const StaticPaintInput& s) {
    const float bodyHeight = s.size.height - (labelShown(s) ? labelRow(s) : 0.F);
    KnobGeometry g;
    g.dial = std::max(0.F, std::min(s.size.width, bodyHeight));
    g.dialRect = {(s.size.width - g.dial) / 2, (bodyHeight - g.dial) / 2, g.dial, g.dial};
    g.centre = {g.dialRect.x + (g.dial / 2), g.dialRect.y + (g.dial / 2)};
    g.arcWidth = std::clamp(num(s, "component.knob.arcWidthRatio") * g.dial,
                            num(s, "stroke.arc.min"), num(s, "stroke.arc.max"));
    g.arcRadius = (g.dial - g.arcWidth) / 2;
    return g;
}

float knobStart(const StaticPaintInput& s) {
    return -toRadians(num(s, "component.knob.sweepDegrees") / 2);
}

void knobStatic(const StaticPaintInput& s, DrawList& out) {
    backdrop(s, out);
    const auto g = knobGeometry(s);
    const float discDia = g.dial - (2 * (g.arcWidth + num(s, "component.knob.bodyGap")));
    out.commands.emplace_back(
        draw::Ellipse{circle(g.centre, discDia), Fill{col(s, "color.surface.raised")}});
    out.commands.emplace_back(draw::Arc{g.centre, g.arcRadius, knobStart(s), -knobStart(s),
                                        Stroke{col(s, "color.control.track"), g.arcWidth}});
    if (labelShown(s)) {
        const float row = labelRow(s);
        textRun(out, {0, s.size.height - row, s.size.width, row}, s.label, s.labelFont,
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
    // Bipolar (fillOrigin center): the arc runs from 12 o'clock to the cap, either way.
    const float from = s.fillCentre ? 0.F : start;
    if (end != from) {
        out.commands.emplace_back(
            draw::Arc{g.centre, g.arcRadius, std::min(from, end), std::max(from, end),
                      Stroke{touched ? s.slot.bright : s.slot.base, g.arcWidth}});
    }
    const float dot = (g.arcWidth + num(s, "component.knob.capDotExtra")) *
                      (touched ? num(s, "component.knob.capDotTouchedScale") : 1.F);
    out.commands.emplace_back(draw::Ellipse{circle(onArc(g.centre, g.arcRadius, end), dot),
                                            Fill{col(s, "color.text.primary")}});
    if (!d.valueText.empty()) {
        textRun(out,
                {g.dialRect.x, g.centre.y - (s.valueFont.size * 0.75F), g.dial,
                 s.valueFont.size * 1.5F},
                d.valueText, s.valueFont, col(s, "color.text.primary"), TextAlign::center);
    }
    feedbackTick(d, g.dialRect, out);
}

// ------------------------------------------------------------------ fader

struct FaderGeometry {
    bool vertical = true;
    Rect bar;
};

FaderGeometry faderGeometry(const StaticPaintInput& s) {
    FaderGeometry g;
    g.vertical = s.anatomy != "horizontal";
    const float row = num(s, "component.fader.valueRowHeight");
    const float maxBar = num(s, "component.fader.barMaxWidth");
    if (g.vertical) {
        const float bw = std::max(
            0.F, std::min(s.size.width - num(s, "component.fader.barMarginVertical"), maxBar));
        const float bottom = s.size.height - labelRow(s);
        g.bar = {(s.size.width - bw) / 2, row, bw, std::max(0.F, bottom - row)};
    } else {
        const float bh = std::max(
            0.F, std::min(s.size.height - num(s, "component.fader.barMarginHorizontal"), maxBar));
        g.bar = {0, row + ((s.size.height - row - bh) / 2), s.size.width, bh};
    }
    return g;
}

void faderStatic(const StaticPaintInput& s, DrawList& out) {
    backdrop(s, out);
    const auto g = faderGeometry(s);
    out.commands.emplace_back(
        draw::RoundedRectangle{g.bar, num(s, "radius.sm"), Fill{col(s, "color.control.track")}});
    if (s.label.empty()) {
        return;
    }
    if (g.vertical) {
        const float row = labelRow(s);
        textRun(out, {0, s.size.height - row, s.size.width, row}, s.label, s.labelFont,
                col(s, "color.text.primary"), TextAlign::center);
    } else {
        const float row = num(s, "component.fader.valueRowHeight");
        textRun(out, {0, 0, s.size.width / 2, row}, s.label, s.labelFont,
                col(s, "color.text.primary"), TextAlign::left);
    }
}

void faderDynamic(const DynamicPaintInput& d, DrawList& out) {
    const auto& s = *d.control;
    const auto g = faderGeometry(s);
    const bool touched = d.state == ControlVisualState::touched;
    const float pos = std::clamp(d.position[0], 0.F, 1.F);
    const float radius = num(s, "radius.sm");
    const float thick = num(s, touched ? "component.fader.valueLineThicknessTouched"
                                       : "component.fader.valueLineThickness");
    const float over = num(s, "component.fader.valueLineOverhang");
    const Rgba fill = touched ? s.slot.bright : s.slot.base;
    const float row = num(s, "component.fader.valueRowHeight");
    if (g.vertical) {
        const float len = pos * g.bar.height;
        // Bipolar: the fill runs between mid-travel and the cap, and a tick marks the middle.
        const float from = s.fillCentre ? g.bar.height / 2 : 0.F;
        const float lo = std::min(from, len);
        const float fillLen = std::abs(len - from);
        if (fillLen > 0) {
            out.commands.emplace_back(draw::RoundedRectangle{
                {g.bar.x, g.bar.bottom() - lo - fillLen, g.bar.width, fillLen},
                radius,
                Fill{fill}});
        }
        if (s.fillCentre) {
            out.commands.emplace_back(
                draw::Rectangle{{g.bar.x - over, g.bar.bottom() - from - (thick / 4),
                                 g.bar.width + (2 * over), thick / 2},
                                Fill{col(s, "color.text.secondary")}});
        }
        const float y = std::clamp(g.bar.bottom() - len - (thick / 2), g.bar.y,
                                   std::max(g.bar.y, g.bar.bottom() - thick));
        out.commands.emplace_back(
            draw::Rectangle{{g.bar.x - over, y, g.bar.width + (2 * over), thick},
                            Fill{col(s, "color.text.primary")}});
        if (!d.valueText.empty()) {
            textRun(out, {0, 0, s.size.width, row}, d.valueText, s.valueFont,
                    col(s, "color.text.primary"), TextAlign::center);
        }
    } else {
        const float len = pos * g.bar.width;
        const float from = s.fillCentre ? g.bar.width / 2 : 0.F;
        const float fillLen = std::abs(len - from);
        if (fillLen > 0) {
            out.commands.emplace_back(draw::RoundedRectangle{
                {g.bar.x + std::min(from, len), g.bar.y, fillLen, g.bar.height},
                radius,
                Fill{fill}});
        }
        if (s.fillCentre) {
            out.commands.emplace_back(draw::Rectangle{{g.bar.x + from - (thick / 4), g.bar.y - over,
                                                       thick / 2, g.bar.height + (2 * over)},
                                                      Fill{col(s, "color.text.secondary")}});
        }
        const float x = std::clamp(g.bar.x + len - (thick / 2), g.bar.x,
                                   std::max(g.bar.x, g.bar.right() - thick));
        out.commands.emplace_back(
            draw::Rectangle{{x, g.bar.y - over, thick, g.bar.height + (2 * over)},
                            Fill{col(s, "color.text.primary")}});
        if (!d.valueText.empty()) {
            textRun(out, {s.size.width / 2, 0, s.size.width / 2, row}, d.valueText, s.valueFont,
                    col(s, "color.text.primary"), TextAlign::right);
        }
    }
    feedbackTick(d, {0, 0, s.size.width, s.size.height}, out);
}

// ----------------------------------------------------------------- button

void buttonStatic(const StaticPaintInput& s, DrawList& out) { backdrop(s, out); }

void buttonDynamic(const DynamicPaintInput& d, DrawList& out) {
    const auto& s = *d.control;
    const float h = std::clamp(d.pressHighlight, 0.F, 1.F);
    const float radius = num(s, "radius.md");
    const Rect body{0, 0, s.size.width, s.size.height};
    out.commands.emplace_back(
        draw::RoundedRectangle{body, radius, Fill{mix(s.slot.dim, s.slot.base, h)}});
    if (h < 1.F) {
        const float bw = num(s, "component.button.borderWidth");
        out.commands.emplace_back(
            draw::RoundedRectangle{body.inset(bw / 2), radius - (bw / 2), Stroke{s.slot.base, bw}});
    }
    if (!s.label.empty()) {
        const float inset = num(s, "component.button.labelInset");
        textRun(out, {inset, 0, s.size.width - (2 * inset), s.size.height}, s.label, s.labelFont,
                h >= num(s, "component.button.labelInvertAt") ? s.slot.onColor
                                                              : col(s, "color.text.primary"),
                TextAlign::center);
    }
    feedbackTick(d, body, out);
}

// ----------------------------------------------------------------- xyPad

Rect xyField(const StaticPaintInput& s) {
    return {0, 0, s.size.width, s.size.height - (labelShown(s) ? labelRow(s) : 0.F)};
}

void xyStatic(const StaticPaintInput& s, DrawList& out) {
    backdrop(s, out);
    const Rect f = xyField(s);
    const float radius = num(s, "radius.lg");
    out.commands.emplace_back(
        draw::RoundedRectangle{f, radius, Fill{col(s, "color.surface.raised")}});
    const float bw = num(s, "component.xyPad.borderWidth");
    out.commands.emplace_back(draw::RoundedRectangle{f.inset(bw / 2), radius - (bw / 2),
                                                     Stroke{col(s, "color.border.default"), bw}});
    const int parts = static_cast<int>(num(s, "component.xyPad.gridDivisions"));
    const Stroke grid{col(s, "color.border.subtle"), num(s, "component.xyPad.gridLineWidth")};
    for (int i = 1; i < parts; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(parts);
        out.commands.emplace_back(
            draw::Line{{f.x + (t * f.width), f.y}, {f.x + (t * f.width), f.bottom()}, grid});
        out.commands.emplace_back(
            draw::Line{{f.x, f.y + (t * f.height)}, {f.right(), f.y + (t * f.height)}, grid});
    }
    if (labelShown(s)) {
        const float row = labelRow(s);
        textRun(out, {0, s.size.height - row, s.size.width, row}, s.label, s.labelFont,
                col(s, "color.text.primary"), TextAlign::center);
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
    const Rect puckRect = circle(puck, num(s, "component.xyPad.puckDiameter"));
    out.commands.emplace_back(draw::Ellipse{puckRect, Fill{s.slot.base}});
    if (touched) {
        out.commands.emplace_back(
            draw::Ellipse{puckRect, Stroke{col(s, "color.text.primary"),
                                           num(s, "component.xyPad.puckRingWidthTouched")}});
    }
    if (!d.valueText.empty()) {
        const float inset = num(s, "component.xyPad.readoutInset");
        textRun(out, {f.x + inset, f.y + inset, f.width - (2 * inset), s.labelFont.size * 1.5F},
                d.valueText, s.labelFont, col(s, "color.text.secondary"), TextAlign::left);
    }
    feedbackTick(d, f, out);
}

// ---------------------------------------------------------------- drumPad

void padStatic(const StaticPaintInput& s, DrawList& out) { backdrop(s, out); }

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
        textRun(out, {inset, inset, s.size.width - (2 * inset), labelRow(s)}, s.label, s.labelFont,
                text, TextAlign::left);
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

void octaveButton(const DynamicPaintInput& d, Rect r, const char* glyph, bool enabled,
                  DrawList& out) {
    const auto& s = *d.control;
    const Rect body = r.inset(num(s, "space.half"));
    out.commands.emplace_back(
        draw::RoundedRectangle{body, num(s, "radius.sm"), Fill{col(s, "color.surface.raised")}});
    textRun(out, body, glyph, s.valueFont,
            col(s, enabled ? "color.text.primary" : "color.text.disabled"), TextAlign::center);
}

void keyboardDynamic(const DynamicPaintInput& d, DrawList& out) {
    const auto& s = *d.control;
    const auto layout = controls::keyboardLayout(s.size);
    const int shift = 12 * d.octave;
    octaveButton(d, layout.octaveDown, "\xE2\x88\x92", s.lowNote + shift - 12 >= 0, out);
    octaveButton(d, layout.octaveUp, "+", s.highNote + shift + 12 <= 127, out);
    textRun(out, layout.readout, controls::noteName(s.lowNote + shift), s.labelFont,
            col(s, "color.text.primary"), TextAlign::center);

    const float gap = num(s, "component.keyboard.keyGap");
    const float barH = num(s, "component.keyboard.pressedBarHeight");
    const float barInset = num(s, "component.keyboard.pressedBarInset");
    const float radius = num(s, "radius.sm");
    const FontSpec keyFont{num(s, "type.size.2xs"), FontWeight::medium};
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

// Sixteen drum-pad bodies (§11.6 without decay): dim, bright while sounding; note name top-left.
void padGridDynamic(const DynamicPaintInput& d, DrawList& out) {
    const auto& s = *d.control;
    const float gap = num(s, "component.padGrid.gap");
    const float inset = num(s, "component.padGrid.labelInset");
    const float radius = num(s, "radius.md");
    const FontSpec font{num(s, "type.size.2xs"), FontWeight::medium};
    for (int pad = 0; pad < controls::kPadColumns * controls::kPadRows; ++pad) {
        const Rect r = controls::padRect(s.size, pad).inset(gap / 2);
        const int note = s.lowNote + pad;
        const bool on = sounding(d, note);
        out.commands.emplace_back(
            draw::RoundedRectangle{r, radius, Fill{on ? s.slot.bright : s.slot.dim}});
        textRun(out,
                {r.x + inset, r.y + inset, std::max(0.F, r.width - (2 * inset)), font.size * 1.5F},
                controls::noteName(note), font, on ? s.slot.onColor : col(s, "color.text.primary"),
                TextAlign::left);
    }
}

// ------------------------------------------------------------ label, group

void labelStatic(const StaticPaintInput& s, DrawList& out) {
    backdrop(s, out);
    if (!s.label.empty()) {
        // Multi-line text is wrapped and truncated by the renderer (no font metrics here).
        out.commands.emplace_back(draw::Text{
            {0, 0, s.size.width, s.size.height}, s.label, s.labelFont, s.textColour, s.align});
    }
}

void groupStatic(const StaticPaintInput& s, DrawList& out) {
    backdrop(s, out);
    const Rect body{0, 0, s.size.width, s.size.height};
    const float radius = num(s, "radius.lg");
    out.commands.emplace_back(
        draw::RoundedRectangle{body, radius, Fill{col(s, "color.surface.chrome")}});
    const float bw = num(s, "component.group.borderWidth");
    out.commands.emplace_back(draw::RoundedRectangle{body.inset(bw / 2), radius - (bw / 2),
                                                     Stroke{col(s, "color.border.subtle"), bw}});
    if (!s.label.empty()) {
        std::string caps = s.label;
        std::transform(caps.begin(), caps.end(), caps.begin(),
                       [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        const float inset = num(s, "component.group.titleInset");
        textRun(out,
                {inset, 0, s.size.width - (2 * inset), num(s, "component.group.titleRowHeight")},
                caps, s.labelFont, col(s, "color.text.secondary"), TextAlign::left);
    }
}

}  // namespace

void registerBuiltinPainters(PainterRegistry& registry) {
    registry.add("knob", {&knobStatic, &knobDynamic, ""});
    registry.add("fader", {&faderStatic, &faderDynamic, "orientation"});
    registry.add("button", {&buttonStatic, &buttonDynamic, "behavior"});
    registry.add("xyPad", {&xyStatic, &xyDynamic, ""});
    registry.add("drumPad", {&padStatic, &padDynamic, ""});
    registry.add("label", {&labelStatic, nullptr, ""});
    registry.add("group", {&groupStatic, nullptr, ""});
    registry.add("keyboard", {&backdrop, &keyboardDynamic, ""});
    registry.add("padGrid", {&backdrop, &padGridDynamic, ""});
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

}  // namespace ms::presentation
