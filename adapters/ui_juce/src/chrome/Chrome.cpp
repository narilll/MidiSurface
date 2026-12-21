#include "ms/ui_juce/chrome/Chrome.h"

#include "ms/ui_juce/render/Render.h"

#include <algorithm>
#include <utility>

namespace ms::ui_juce {
namespace {

juce::String prop(const juce::Component& c, const char* key) {
    return c.getProperties()[key].toString();
}

}  // namespace

presentation::Insets platformInsets(const juce::Component& c) {
    if (!c.isShowing()) {
        return {};
    }
    const auto* d =
        juce::Desktop::getInstance().getDisplays().getDisplayForRect(c.getScreenBounds());
    if (d == nullptr) {
        return {};
    }
#if JUCE_IOS
    const auto area = d->userBounds.toNearestInt();  // the app window
#else
    const auto area = d->logicalBounds.toNearestInt();  // the screen; insets: the camera
#endif
    const auto safe = c.getLocalArea(nullptr, d->safeAreaInsets.subtractedFrom(area));
    const auto b = c.getLocalBounds();
    const auto at = [](int v) { return static_cast<float>(std::max(0, v)); };
    return {at(safe.getY()), at(safe.getX()), at(b.getBottom() - safe.getBottom()),
            at(b.getRight() - safe.getRight())};
}

presentation::ScreenFrame screenFrameOf(const juce::Component& c,
                                        const design::ResolvedTheme& theme) {
    return presentation::screenFrame(
        {static_cast<float>(c.getWidth()), static_cast<float>(c.getHeight())}, platformInsets(c),
        theme);
}

juce::Rectangle<int> toJuce(const foundation::Rect& r) {
    return juce::Rectangle<float>{r.x, r.y, r.width, r.height}.toNearestInt();
}

void setLook(juce::Button& b, const char* variant, const char* radiusToken) {
    b.getProperties().set("ms.variant", variant);
    if (radiusToken != nullptr) {
        b.getProperties().set("ms.radius", radiusToken);
    }
}

void setDot(juce::Button& b, const char* colourToken) {
    if (colourToken == nullptr) {
        b.getProperties().remove("ms.dot");
    } else if (prop(b, "ms.dot") != colourToken) {
        b.getProperties().set("ms.dot", colourToken);
        b.repaint();
    }
}

MsLookAndFeel::MsLookAndFeel(const design::ResolvedTheme& theme, Typefaces faces)
    : theme_(theme), faces_(std::move(faces)) {
    juce::Typeface::clearTypefaceCache();  // faces resolved before this look are dropped
    const auto c = [&](const char* token) { return toColour(theme_.colour(token)); };
    setColour(juce::ResizableWindow::backgroundColourId, c("color.surface.base"));
    setColour(juce::PopupMenu::backgroundColourId, c("color.surface.overlay"));
    setColour(juce::PopupMenu::textColourId, c("color.text.primary"));
    setColour(juce::PopupMenu::headerTextColourId, c("color.text.secondary"));
    setColour(juce::PopupMenu::highlightedBackgroundColourId, c("color.accent.dim"));
    setColour(juce::PopupMenu::highlightedTextColourId, c("color.text.primary"));
    setColour(juce::AlertWindow::backgroundColourId, c("color.surface.overlay"));
    setColour(juce::AlertWindow::textColourId, c("color.text.primary"));
    setColour(juce::AlertWindow::outlineColourId, c("color.border.default"));
    setColour(juce::TextButton::buttonColourId, c("color.surface.raised"));
    setColour(juce::TextButton::buttonOnColourId, c("color.surface.pressed"));
    setColour(juce::TextButton::textColourOffId, c("color.text.primary"));
    setColour(juce::TextButton::textColourOnId, c("color.accent.default"));
    setColour(juce::ScrollBar::thumbColourId, c("color.border.strong"));
    setColour(juce::ToggleButton::textColourId, c("color.text.primary"));
    setColour(juce::ToggleButton::tickColourId, c("color.accent.default"));
    setColour(juce::ToggleButton::tickDisabledColourId, c("color.text.disabled"));
    setColour(juce::Label::textColourId, c("color.text.primary"));
    setColour(juce::TextEditor::backgroundColourId, c("color.surface.sunken"));
    setColour(juce::TextEditor::textColourId, c("color.text.primary"));
    setColour(juce::TextEditor::outlineColourId, c("color.border.default"));
    setColour(juce::TextEditor::focusedOutlineColourId, c("color.accent.default"));
    setColour(juce::CaretComponent::caretColourId, c("color.accent.default"));
    setColour(juce::ComboBox::backgroundColourId, c("color.surface.raised"));
    setColour(juce::ComboBox::textColourId, c("color.text.primary"));
    setColour(juce::ComboBox::outlineColourId, c("color.border.default"));
    setColour(juce::ComboBox::arrowColourId, c("color.text.secondary"));
    setColour(juce::ListBox::backgroundColourId, c("color.surface.base"));
}

juce::Typeface::Ptr MsLookAndFeel::getTypefaceForFont(const juce::Font& font) {
    const auto name = font.getTypefaceName();
    juce::Typeface::Ptr face;
    if (name == kValueFamily) {
        face = font.isBold() ? faces_.valueStrong : faces_.value;
    } else if (name == juce::Font::getDefaultSansSerifFontName()) {
        face = font.isBold() ? faces_.legendStrong : faces_.legend;
    }
    return face != nullptr ? face : LookAndFeel_V4::getTypefaceForFont(font);
}

void MsLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b,
                                         const juce::Colour& background, bool highlighted,
                                         bool down) {
    const auto c = [&](const char* token) { return toColour(theme_.colour(token)); };
    const auto variant = prop(b, "ms.variant");
    const auto bounds = b.getLocalBounds().toFloat().reduced(0.5F);
    const auto radiusToken = prop(b, "ms.radius");
    const float radius = radiusToken.isNotEmpty() ? theme_.number(radiusToken.toRawUTF8())
                         : variant.isNotEmpty()   ? theme_.number("radius.sm")
                                                  : theme_.number("radius.md");
    const bool active = highlighted || down;
    std::optional<juce::Colour> fill;
    std::optional<juce::Colour> border;
    if (variant == "primary") {
        fill = c(down ? "color.accent.bright" : "color.accent.default");
    } else if (variant == "secondary") {
        fill = c(active ? "color.surface.pressed" : "color.surface.chrome");
        border = c("color.border.default");
    } else if (variant == "tinted") {
        fill = c(active ? "color.surface.pressed" : "color.accent.dim");
    } else if (variant == "ghost") {
        if (b.getToggleState() || active) {
            fill = c("color.surface.pressed");
        }
    } else {
        fill = active ? background.brighter(theme_.number("component.chrome.fieldOutlineAlpha") / 4)
                      : background;
        border = c("color.border.subtle");
    }
    if (!b.isEnabled() && fill) {
        fill = fill->withMultipliedAlpha(theme_.number("component.chrome.fieldOutlineAlpha"));
    }
    if (fill) {
        g.setColour(*fill);
        g.fillRoundedRectangle(bounds, radius);
    }
    if (border) {
        g.setColour(*border);
        g.drawRoundedRectangle(bounds, radius, theme_.number("stroke.hairline"));
    }
}

juce::Font MsLookAndFeel::getTextButtonFont(juce::TextButton& b, int buttonHeight) {
    const auto variant = prop(b, "ms.variant");
    if (variant.isEmpty()) {
        return LookAndFeel_V4::getTextButtonFont(b, buttonHeight);
    }
    const bool strong = variant == "primary" || variant == "tinted";
    return juce::Font{juce::FontOptions{theme_.number("type.size.md"),
                                        strong ? juce::Font::bold : juce::Font::plain}};
}

void MsLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool highlighted,
                                   bool down) {
    const auto variant = prop(b, "ms.variant");
    if (variant.isEmpty()) {
        LookAndFeel_V4::drawButtonText(g, b, highlighted, down);
        return;
    }
    const auto c = [&](const char* token) { return toColour(theme_.colour(token)); };
    juce::Colour text = c("color.text.primary");
    if (!b.isEnabled()) {
        text = c("color.text.disabled");
    } else if (variant == "primary") {
        text = c("color.text.onColor");
    } else if (variant == "tinted") {
        text = c("color.accent.bright");
    } else if (b.getToggleState()) {
        text = c("color.accent.default");
    } else if (b.findColour(juce::TextButton::textColourOffId) !=
               findColour(juce::TextButton::textColourOffId)) {
        text = b.findColour(juce::TextButton::textColourOffId);  // set on the button itself
    }
    const auto font = getTextButtonFont(b, b.getHeight());
    g.setFont(font);
    auto area = b.getLocalBounds().reduced(juce::roundToInt(theme_.number("space.2")), 0);
    const auto dot = prop(b, "ms.dot");
    if (dot.isNotEmpty()) {
        const float d = theme_.number("component.chrome.statusDotDiameter");
        const float gap = theme_.number("space.2");
        const float textW = juce::GlyphArrangement::getStringWidth(font, b.getButtonText());
        const float total = std::min(static_cast<float>(area.getWidth()), d + gap + textW);
        const float x = static_cast<float>(area.getCentreX()) - (total / 2);
        g.setColour(toColour(theme_.colour(dot.toRawUTF8())));
        g.fillEllipse(x, static_cast<float>(area.getCentreY()) - (d / 2), d, d);
        area = area.withLeft(juce::roundToInt(x + d + gap))
                   .withWidth(juce::roundToInt(total - d - gap) + 1);
    }
    g.setColour(text);
    g.drawFittedText(b.getButtonText(), area, juce::Justification::centred, 1, 1.F);
}

void MsLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height) {
    const auto r =
        juce::Rectangle<float>(0, 0, static_cast<float>(width), static_cast<float>(height));
    g.fillAll(findColour(juce::PopupMenu::backgroundColourId));
    g.setColour(toColour(theme_.colour("color.border.strong")));
    g.drawRect(r, theme_.number("stroke.hairline"));
}

void MsLookAndFeel::getIdealPopupMenuItemSize(const juce::String& text, bool isSeparator,
                                              int standardMenuItemHeight, int& idealWidth,
                                              int& idealHeight) {
    LookAndFeel_V4::getIdealPopupMenuItemSize(text, isSeparator, standardMenuItemHeight, idealWidth,
                                              idealHeight);
    if (!isSeparator) {
        idealHeight = juce::roundToInt(theme_.number("component.chrome.rowHeight"));
        idealWidth += juce::roundToInt(theme_.number("space.6"));
    }
}

juce::Font MsLookAndFeel::getPopupMenuFont() {
    return juce::Font{juce::FontOptions{theme_.number("type.size.md")}};
}

}  // namespace ms::ui_juce
