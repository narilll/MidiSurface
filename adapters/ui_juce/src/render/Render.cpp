#include "ms/ui_juce/render/Render.h"

#include <utility>

namespace ms::ui_juce {

juce::Colour toColour(design::Rgba colour) { return {colour.r, colour.g, colour.b, colour.a}; }

namespace {

juce::Rectangle<float> toRect(const foundation::Rect& r, foundation::Point origin) {
    return {r.x + origin.x, r.y + origin.y, r.width, r.height};
}

juce::Point<float> toPoint(foundation::Point p, foundation::Point origin) {
    return {p.x + origin.x, p.y + origin.y};
}

// Fill: the shape is filled; Stroke: it is outlined (the callers pass the shape-specific draw).
template <class FillFn, class StrokeFn>
void paintWith(juce::Graphics& g, const presentation::Paint& paint, FillFn&& fill,
               StrokeFn&& stroke) {
    if (const auto* f = std::get_if<presentation::Fill>(&paint)) {
        g.setColour(toColour(f->colour));
        std::forward<FillFn>(fill)();
    } else if (const auto* s = std::get_if<presentation::Stroke>(&paint)) {
        g.setColour(toColour(s->colour));
        std::forward<StrokeFn>(stroke)(s->width);
    }
}

juce::Justification toJustification(presentation::TextAlign align) {
    switch (align) {
    case presentation::TextAlign::left:
        return juce::Justification::centredLeft;
    case presentation::TextAlign::right:
        return juce::Justification::centredRight;
    case presentation::TextAlign::center:
        break;
    }
    return juce::Justification::centred;
}

}  // namespace

juce::Font toFont(const presentation::FontSpec& spec) {
    const bool bold = spec.weight == presentation::FontWeight::semibold;
    auto options = juce::FontOptions{}
                       .withPointHeight(spec.size)  // the em size, as the design tokens mean it
                       .withStyle(bold ? "Bold" : "Regular");
    if (spec.family == presentation::FontFamily::value) {
        options = options.withName(kValueFamily);
    }
    juce::Font font{options};
    if (spec.tracking != 0 && font.getHeight() > 0) {  // JUCE kerning is relative to the height
        font = font.withExtraKerningFactor(spec.tracking * spec.size / font.getHeight());
    }
    return font;
}

namespace {

struct Visitor {
    juce::Graphics& g;
    foundation::Point origin;

    void operator()(const presentation::draw::Rectangle& c) const {
        const auto r = toRect(c.rect, origin);
        paintWith(g, c.paint, [&] { g.fillRect(r); }, [&](float w) { g.drawRect(r, w); });
    }
    void operator()(const presentation::draw::RoundedRectangle& c) const {
        const auto r = toRect(c.rect, origin);
        paintWith(
            g, c.paint, [&] { g.fillRoundedRectangle(r, c.radius); },
            [&](float w) { g.drawRoundedRectangle(r, c.radius, w); });
    }
    void operator()(const presentation::draw::Ellipse& c) const {
        const auto r = toRect(c.rect, origin);
        paintWith(g, c.paint, [&] { g.fillEllipse(r); }, [&](float w) { g.drawEllipse(r, w); });
    }
    void operator()(const presentation::draw::Arc& c) const {
        const auto centre = toPoint(c.centre, origin);
        juce::Path path;
        path.addCentredArc(centre.x, centre.y, c.radius, c.radius, 0.F, c.startRadians,
                           c.endRadians, true);
        g.setColour(toColour(c.stroke.colour));
        g.strokePath(path, juce::PathStrokeType(c.stroke.width, juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));
    }
    void operator()(const presentation::draw::Line& c) const {
        g.setColour(toColour(c.stroke.colour));
        g.drawLine({toPoint(c.from, origin), toPoint(c.to, origin)}, c.stroke.width);
    }
    void operator()(const presentation::draw::Text& c) const {
        const auto font = toFont(c.font);
        const auto text = juce::String::fromUTF8(c.text.c_str());
        const auto r = toRect(c.rect, origin);
        g.setColour(toColour(c.colour));
        g.setFont(font);
        g.drawText(text, r.toNearestInt(), toJustification(c.align), true);
        if (c.rule.width > 0) {  // the printed rule after a left-aligned legend
            const float from =
                r.getX() + (text.isEmpty()
                                ? 0.F
                                : juce::GlyphArrangement::getStringWidth(font, text) + c.ruleGap);
            if (from < r.getRight()) {
                g.setColour(toColour(c.rule.colour));
                g.fillRect(juce::Rectangle<float>{from, r.getCentreY() - (c.rule.width / 2),
                                                  r.getRight() - from, c.rule.width});
            }
        }
    }
};

}  // namespace

void renderDrawList(juce::Graphics& g, const presentation::DrawList& list,
                    foundation::Point origin) {
    const Visitor visitor{g, origin};
    for (const auto& command : list.commands) {
        std::visit(visitor, command);
    }
}

void renderScene(juce::Graphics& g, const presentation::SurfaceScene& scene) {
    g.fillAll(toColour(scene.background));
    for (const auto& control : scene.controls) {
        const juce::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(
            toRect(control.frame, {}).expanded(scene.bleed).getSmallestIntegerContainer());
        if (scene.drawScale == 1.F) {
            renderDrawList(g, control.drawList, {control.frame.x, control.frame.y});
        } else {
            g.addTransform(juce::AffineTransform::scale(scene.drawScale)
                               .translated(control.frame.x, control.frame.y));
            renderDrawList(g, control.drawList, {});
        }
    }
}

}  // namespace ms::ui_juce
