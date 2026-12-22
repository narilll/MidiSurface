#include "ms/ui_juce/render/Render.h"

#include <algorithm>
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

namespace {

// The image placed in a canvas-sized layer by `fit`, then the dim overlay over the image only.
juce::Image fitImage(const juce::Image& src, juce::Rectangle<int> canvas,
                     const presentation::SceneBackdrop& backdrop) {
    juce::Image layer(juce::Image::ARGB, canvas.getWidth(), canvas.getHeight(), true);
    const auto box = layer.getBounds().toFloat();
    const auto size = src.getBounds().toFloat();
    juce::Rectangle<float> dest = box;
    if (backdrop.fit != model::BackgroundFit::stretch) {
        const float sx = box.getWidth() / size.getWidth();
        const float sy = box.getHeight() / size.getHeight();
        const float scale =
            backdrop.fit == model::BackgroundFit::cover ? std::max(sx, sy) : std::min(sx, sy);
        dest = size.withZeroOrigin()
                   .transformedBy(juce::AffineTransform::scale(scale))
                   .withCentre(box.getCentre());
    }
    juce::Graphics lg(layer);
    lg.reduceClipRegion(layer.getBounds());
    lg.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    lg.drawImage(src, dest, juce::RectanglePlacement::stretchToFit);
    lg.setColour(toColour(backdrop.dimColour));
    lg.fillRect(dest.getIntersection(box));
    return layer;
}

}  // namespace

void BackdropCache::paint(juce::Graphics& g, const presentation::SurfaceScene& scene) {
    const auto& b = scene.backdrop;
    if (b.image == nullptr) {
        return;
    }
    if (b.image != source_) {  // decode once per distinct image
        source_ = b.image;
        decoded_ = {};
        fitted_ = {};
        juce::MemoryOutputStream bytes;
        if (juce::Base64::convertFromBase64(bytes, juce::String(*b.image))) {
            decoded_ = juce::ImageFileFormat::loadFrom(bytes.getData(), bytes.getDataSize());
        }
    }
    const auto& cr = scene.layout.canvasRect;
    const auto canvas = juce::Rectangle<float>{cr.x, cr.y, cr.width, cr.height}.toNearestInt();
    if (!decoded_.isValid() || canvas.isEmpty()) {
        return;
    }
    if (!fitted_.isValid() || canvas != fittedRect_ || !(b == fittedFor_)) {
        fitted_ = fitImage(decoded_, canvas, b);
        fittedRect_ = canvas;
        fittedFor_ = b;
    }
    g.drawImageAt(fitted_, canvas.getX(), canvas.getY());
}

void renderScene(juce::Graphics& g, const presentation::SurfaceScene& scene,
                 BackdropCache* backdrop) {
    g.fillAll(toColour(scene.background));
    if (backdrop != nullptr) {
        backdrop->paint(g, scene);
    }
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
