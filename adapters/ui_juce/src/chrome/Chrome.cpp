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

presentation::Insets platformInsets(const juce::Component& c, bool hosted) {
    if (hosted || !c.isShowing()) {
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
                                        const design::ResolvedTheme& theme, bool hosted) {
    return presentation::screenFrame(
        {static_cast<float>(c.getWidth()), static_cast<float>(c.getHeight())},
        platformInsets(c, hosted), theme);
}

juce::Rectangle<int> toJuce(const foundation::Rect& r) {
    return juce::Rectangle<float>{r.x, r.y, r.width, r.height}.toNearestInt();
}

juce::Font legendFont(const design::ResolvedTheme& theme, const char* sizeToken) {
    return toFont({theme.number(sizeToken), presentation::FontWeight::semibold,
                   presentation::FontFamily::legend, theme.number("type.tracking.caps")});
}

juce::Font valueFont(const design::ResolvedTheme& theme, const char* sizeToken, bool bold) {
    return toFont({theme.number(sizeToken),
                   bold ? presentation::FontWeight::semibold : presentation::FontWeight::medium,
                   presentation::FontFamily::value, 0});
}

int textWidth(const juce::Font& font, const juce::String& text) {
    return juce::GlyphArrangement::getStringWidthInt(font, text) + 1;
}

void paintStrip(juce::Graphics& g, const design::ResolvedTheme& theme, int width, int bottom) {
    g.setColour(toColour(theme.colour("color.surface.chrome")));
    g.fillRect(0, 0, width, bottom);
    const int rule = juce::roundToInt(theme.number("stroke.hairline"));
    g.setColour(toColour(theme.colour("color.border.default")));
    g.fillRect(0, bottom - rule, width, rule);
}

namespace {
// The number and name of a strip tab, and the gap between them.
struct TabText {
    juce::Font number, name;
    juce::String numberText;
    int gap;
};
TabText tabText(const design::ResolvedTheme& t, std::size_t number) {
    return {valueFont(t, "type.size.md"), legendFont(t, "type.size.md"),
            juce::String(static_cast<int>(number)),
            juce::roundToInt(t.number("space.1") + t.number("space.half"))};
}
}  // namespace

int stripTabWidth(const design::ResolvedTheme& theme, std::size_t number,
                  const juce::String& name) {
    const auto tt = tabText(theme, number);
    const int w = textWidth(tt.number, tt.numberText) + tt.gap +
                  textWidth(tt.name, name.toUpperCase()) +
                  (2 * juce::roundToInt(theme.number("space.3")));
    return std::max(w, juce::roundToInt(theme.number("component.chrome.stripTabMinWidth")));
}

void paintStripTab(juce::Graphics& g, const design::ResolvedTheme& theme, juce::Rectangle<int> r,
                   std::size_t number, const juce::String& name, bool active) {
    const auto tt = tabText(theme, number);
    const auto upper = name.toUpperCase();
    const int nw = textWidth(tt.number, tt.numberText);
    const int total = std::min(r.getWidth(), nw + tt.gap + textWidth(tt.name, upper));
    auto row = r.withSizeKeepingCentre(total, r.getHeight());
    g.setFont(tt.number);
    g.setColour(toColour(theme.colour(active ? "color.text.primary" : "color.text.tertiary")));
    g.drawText(tt.numberText, row.removeFromLeft(nw), juce::Justification::centredLeft, false);
    row.removeFromLeft(tt.gap);
    g.setFont(tt.name);
    g.setColour(toColour(theme.colour(active ? "color.text.primary" : "color.text.secondary")));
    g.drawText(upper, row, juce::Justification::centredLeft, true);
    if (active) {
        const int bar = juce::roundToInt(theme.number("component.chrome.tabBarHeight"));
        g.setColour(toColour(theme.colour("color.text.primary")));
        g.fillRect(r.withTop(r.getBottom() - bar));
    }
}

int linkStatusWidth(const design::ResolvedTheme& theme, const juce::String& text) {
    const auto f = valueFont(theme, "type.size.xs");
    const int gap = juce::roundToInt(theme.number("space.2"));
    return juce::roundToInt(theme.number("component.chrome.statusDotDiameter")) + gap +
           (text.isEmpty() ? 0 : textWidth(f, text) + gap) +
           (2 * textWidth(f, juce::String::fromUTF8("\xE2\x96\xB2"))) + gap;
}

void paintLinkStatus(juce::Graphics& g, const design::ResolvedTheme& theme, juce::Rectangle<int> r,
                     const char* dotToken, const juce::String& text, const char* textToken,
                     bool outActive, bool inActive) {
    const auto f = valueFont(theme, "type.size.xs");
    const float d = theme.number("component.chrome.statusDotDiameter");
    const int gap = juce::roundToInt(theme.number("space.2"));
    g.setColour(toColour(theme.colour(dotToken)));
    g.fillEllipse(static_cast<float>(r.getX()), static_cast<float>(r.getCentreY()) - (d / 2), d, d);
    r.removeFromLeft(juce::roundToInt(d) + gap);
    g.setFont(f);
    const juce::String up = juce::String::fromUTF8("\xE2\x96\xB2");
    const juce::String down = juce::String::fromUTF8("\xE2\x96\xBC");
    const int mark = textWidth(f, up);
    auto marks = r.removeFromRight((2 * mark) + gap / 2);
    if (text.isNotEmpty()) {
        g.setColour(toColour(theme.colour(textToken)));
        g.drawText(text, r, juce::Justification::centredLeft, true);
    }
    g.setColour(toColour(theme.colour(outActive ? "color.text.primary" : "color.text.tertiary")));
    g.drawText(up, marks.removeFromLeft(mark), juce::Justification::centred, false);
    g.setColour(toColour(theme.colour(inActive ? "color.text.primary" : "color.text.tertiary")));
    g.drawText(down, marks.removeFromRight(mark), juce::Justification::centred, false);
}

LinkStatusButton::LinkStatusButton(const design::ResolvedTheme& theme)
    : juce::Button("Connections"), theme_(theme) {}

void LinkStatusButton::set(const char* dotToken, juce::String text, bool outActive, bool inActive) {
    if (dotToken != dot_ || text != text_ || outActive != out_ || inActive != in_) {
        dot_ = dotToken;
        text_ = std::move(text);
        out_ = outActive;
        in_ = inActive;
        repaint();
    }
}

int LinkStatusButton::bestWidth() const {
    return linkStatusWidth(theme_, text_) + juce::roundToInt(2 * theme_.number("space.1"));
}

void LinkStatusButton::paintButton(juce::Graphics& g, bool highlighted, bool down) {
    if (highlighted || down) {
        g.setColour(toColour(theme_.colour("color.surface.pressed")));
        g.fillRoundedRectangle(getLocalBounds().toFloat(), theme_.number("radius.sm"));
    }
    paintLinkStatus(g, theme_,
                    getLocalBounds().reduced(juce::roundToInt(theme_.number("space.1")), 0), dot_,
                    text_, "color.text.secondary", out_, in_);
}

bool ActivityLamps::update(std::uint64_t out, std::uint64_t in, double nowMs, double holdMs) {
    if (out != lastOut_) {
        lastOut_ = out;
        outAt_ = nowMs;
    }
    if (in != lastIn_) {
        lastIn_ = in;
        inAt_ = nowMs;
    }
    const bool o = nowMs - outAt_ < holdMs;
    const bool i = nowMs - inAt_ < holdMs;
    const bool changed = o != outLit_ || i != inLit_;
    outLit_ = o;
    inLit_ = i;
    return changed;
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
    float radius = radiusToken.isNotEmpty() ? theme_.number(radiusToken.toRawUTF8())
                   : variant.isNotEmpty()   ? theme_.number("radius.sm")
                                            : theme_.number("radius.md");
    if (variant == "ghost" && radiusToken.isEmpty()) {
        radius = 0;  // toggles are flat bodies with a bar (DESIGN_SYSTEM §12.1)
    }
    const bool active = highlighted || down;
    std::optional<juce::Colour> fill;
    std::optional<juce::Colour> border;
    bool bar = false;
    if (variant == "primary") {
        fill = c(down ? "color.accent.bright" : "color.accent.default");
    } else if (variant == "secondary" || variant == "tinted") {
        if (active) {
            fill = c("color.surface.pressed");
        }
        border = c("color.border.control");
    } else if (variant == "ghost") {
        if (b.getToggleState() || down) {
            fill = c("color.surface.pressed");
        }
        bar = b.getToggleState();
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
    if (bar) {
        g.setColour(c("color.text.primary"));
        g.fillRect(b.getLocalBounds().toFloat().withTop(
            static_cast<float>(b.getHeight()) - theme_.number("component.chrome.tabBarHeight")));
    }
}

juce::Font MsLookAndFeel::getTextButtonFont(juce::TextButton& b, int buttonHeight) {
    const auto variant = prop(b, "ms.variant");
    if (variant.isEmpty()) {
        return LookAndFeel_V4::getTextButtonFont(b, buttonHeight);
    }
    return legendFont(theme_, "type.size.sm");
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
    if (b.getProperties().contains("ms.playIcon")) {
        // A triangle as tall as the cap height, centred on it, nudged right for optical balance;
        // the pair triangle + text is centred in the button.
        constexpr float kCapHeight = 0.7F;  // Barlow Semi Condensed cap height / em
        const float h = font.getHeightInPoints() * kCapHeight;
        const float w = h * 0.866F;  // equilateral
        const float gap = h * 0.6F;
        const float textW = juce::GlyphArrangement::getStringWidth(font, b.getButtonText());
        const float x = static_cast<float>(area.getCentreX()) - ((w + gap + textW) / 2);
        // Cap-height band of the centred text: baseline = centre + (ascent - descent) / 2.
        const float baseline =
            static_cast<float>(area.getCentreY()) + ((font.getAscent() - font.getDescent()) / 2);
        const float top = baseline - h;
        juce::Path tri;
        tri.addTriangle(x, top, x, top + h, x + w, top + (h / 2));
        g.fillPath(
            tri.createPathWithRoundedCorners(theme_.number("component.chrome.playIconRadius")),
            juce::AffineTransform::translation(w / 8, 0));
        area = area.withLeft(juce::roundToInt(x + w + gap));
        g.drawText(b.getButtonText(), area, juce::Justification::centredLeft, false);
        return;
    }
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

std::unique_ptr<juce::AlertWindow>
MsLookAndFeel::createAlertWindowForOptions(const juce::MessageBoxOptions& options) {
    auto window = LookAndFeel_V4::createAlertWindowForOptions(options);
    if (window != nullptr) {
        window->setLookAndFeel(this);
    }
    return window;
}

}  // namespace ms::ui_juce
