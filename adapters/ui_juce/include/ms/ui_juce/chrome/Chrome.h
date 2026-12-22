#pragma once

#include "ms/design/Theme.h"
#include "ms/foundation/Geometry.h"
#include "ms/presentation/chrome/Chrome.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <cstddef>
#include <cstdint>

namespace ms::ui_juce {

// Screen chrome shared by the views (DESIGN_SYSTEM §12.0, UI_UX_SPEC §10.5). Thread: main.

// The platform safe-area insets of `c`, in its local pt: the display's safe area (iOS: of the
// app window, which follows Stage Manager and Split View) minus what lies outside `c`.
// `hosted`: zero, the display's safe area does not apply to a hosted view.
[[nodiscard]] presentation::Insets platformInsets(const juce::Component& c, bool hosted);
// presentation::screenFrame for `c`'s size and platform insets.
[[nodiscard]] presentation::ScreenFrame
screenFrameOf(const juce::Component& c, const design::ResolvedTheme& theme, bool hosted);
[[nodiscard]] juce::Rectangle<int> toJuce(const foundation::Rect& r);

// Button looks of the chrome, read by MsLookAndFeel from component properties:
//   "ms.variant": "primary" (ivory fill, graphite ink), "secondary" (no fill, border.control
//                 outline), "tinted" (as secondary), "ghost" (no fill; toggled: pressed body and
//                 a tabBarHeight ivory bar along the bottom); all draw caps legend type;
//                 absent: a raised button in the button's own colours;
//   "ms.radius":  a radius token; absent: radius.sm (variants) or radius.md;
//   "ms.dot":     a colour token of the status dot drawn before the text;
//   "ms.playIcon": set (any value): a drawn play triangle before the text (not the ▶ glyph, which
//                 renders as an emoji on iOS).
void setLook(juce::Button& b, const char* variant, const char* radiusToken = nullptr);
void setDot(juce::Button& b, const char* colourToken);  // nullptr removes the dot

// Night Desk chrome type (DESIGN_SYSTEM §6.3): caps legends in the legend face, semibold, with
// type.tracking.caps; numbers in the value face. `sizeToken` is a type.size token.
[[nodiscard]] juce::Font legendFont(const design::ResolvedTheme& theme, const char* sizeToken);
[[nodiscard]] juce::Font valueFont(const design::ResolvedTheme& theme, const char* sizeToken,
                                   bool bold = false);
// Rounded up plus a point: drawText curtails text that is a fraction too wide.
[[nodiscard]] int textWidth(const juce::Font& font, const juce::String& text);

// The fixed top strip (DESIGN_SYSTEM §12.10): chrome fill from the window top to `bottom`, a 1 pt
// printed rule on its last row.
void paintStrip(juce::Graphics& g, const design::ResolvedTheme& theme, int width, int bottom);
// A numbered page tab ("1 PERFORM"): mono number, caps name; active = primary ink and a
// tabBarHeight ivory bar along the bottom of `r`. stripTabWidth is its width at least
// stripTabMinWidth.
[[nodiscard]] int stripTabWidth(const design::ResolvedTheme& theme, std::size_t number,
                                const juce::String& name);
void paintStripTab(juce::Graphics& g, const design::ResolvedTheme& theme, juce::Rectangle<int> r,
                   std::size_t number, const juce::String& name, bool active);
// Connection status (§12.9): status dot, mono port text, ▲ out ▼ in activity (lit when active).
[[nodiscard]] int linkStatusWidth(const design::ResolvedTheme& theme, const juce::String& text);
void paintLinkStatus(juce::Graphics& g, const design::ResolvedTheme& theme, juce::Rectangle<int> r,
                     const char* dotToken, const juce::String& text, const char* textToken,
                     bool outActive, bool inActive);
// The connection status as a button (library header, editor strip): paintLinkStatus, a pressed
// body while down; a tap opens Connections (the owner's onClick).
class LinkStatusButton final : public juce::Button {
public:
    explicit LinkStatusButton(const design::ResolvedTheme& theme);
    // Repaints only on a change.
    void set(const char* dotToken, juce::String text, bool outActive, bool inActive);
    [[nodiscard]] int bestWidth() const;
    void paintButton(juce::Graphics& g, bool highlighted, bool down) override;

private:
    const design::ResolvedTheme& theme_;
    const char* dot_ = "color.text.tertiary";
    juce::String text_;
    bool out_ = false, in_ = false;
};

// Recent MIDI activity of the facade's counters, for the ▲▼ marks: lit for
// motion.duration.activity after a counter moved. Thread: main.
class ActivityLamps {
public:
    // true when the lit state changed (repaint).
    bool update(std::uint64_t out, std::uint64_t in, double nowMs, double holdMs);
    [[nodiscard]] bool out() const { return outLit_; }
    [[nodiscard]] bool in() const { return inLit_; }

private:
    std::uint64_t lastOut_ = 0, lastIn_ = 0;
    double outAt_ = -1e9, inAt_ = -1e9;
    bool outLit_ = false, inLit_ = false;
};

// The bundled faces (DESIGN_SYSTEM §6.1, ADR-20), loaded by the composition root. A null face
// falls back to the system one.
struct Typefaces {
    juce::Typeface::Ptr legend;        // type.family.legend, medium (Barlow Semi Condensed 500)
    juce::Typeface::Ptr legendStrong;  // semibold (600): the bold style
    juce::Typeface::Ptr value;         // type.family.value, medium (JetBrains Mono 500)
    juce::Typeface::Ptr valueStrong;   // bold (700): the bold style
};

// The app's look: token colours for buttons, menus, alerts and scroll bars, and the bundled faces
// for every font (the default sans-serif is the legend face, kValueFamily the value face).
// Installed as the default look and feel by the composition root.
class MsLookAndFeel final : public juce::LookAndFeel_V4 {
public:
    MsLookAndFeel(const design::ResolvedTheme& theme, Typefaces faces);

    juce::Typeface::Ptr getTypefaceForFont(const juce::Font& font) override;

    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour& background,
                              bool highlighted, bool down) override;
    void drawButtonText(juce::Graphics& g, juce::TextButton& b, bool highlighted,
                        bool down) override;
    juce::Font getTextButtonFont(juce::TextButton& b, int buttonHeight) override;
    void drawPopupMenuBackground(juce::Graphics& g, int width, int height) override;
    void getIdealPopupMenuItemSize(const juce::String& text, bool isSeparator,
                                   int standardMenuItemHeight, int& idealWidth,
                                   int& idealHeight) override;
    juce::Font getPopupMenuFont() override;
    // An alert window is a desktop window: it takes this look itself, not the process default
    // (which is JUCE's in the plug-in).
    std::unique_ptr<juce::AlertWindow>
    createAlertWindowForOptions(const juce::MessageBoxOptions& options) override;

private:
    const design::ResolvedTheme& theme_;
    Typefaces faces_;
};

}  // namespace ms::ui_juce
