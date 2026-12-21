#pragma once

#include "ms/design/Theme.h"
#include "ms/foundation/Geometry.h"
#include "ms/presentation/chrome/Chrome.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace ms::ui_juce {

// Screen chrome shared by the views (DESIGN_SYSTEM §12.0, UI_UX_SPEC §10.5). Thread: main.

// The platform safe-area insets of `c`, in its local pt: the display's safe area (iOS: of the
// app window, which follows Stage Manager and Split View) minus what lies outside `c`.
[[nodiscard]] presentation::Insets platformInsets(const juce::Component& c);
// presentation::screenFrame for `c`'s size and platform insets.
[[nodiscard]] presentation::ScreenFrame screenFrameOf(const juce::Component& c,
                                                      const design::ResolvedTheme& theme);
[[nodiscard]] juce::Rectangle<int> toJuce(const foundation::Rect& r);

// Button looks of the chrome, read by MsLookAndFeel from component properties:
//   "ms.variant": "primary" (accent fill), "secondary" (chrome fill, border), "tinted" (accent
//                 dim fill, accent text), "ghost" (no fill; toggled: pressed fill, accent text);
//                 absent: a raised rounded button in the button's own colours;
//   "ms.radius":  a radius token; absent: radius.sm (variants) or radius.md;
//   "ms.dot":     a colour token of the status dot drawn before the text.
void setLook(juce::Button& b, const char* variant, const char* radiusToken = nullptr);
void setDot(juce::Button& b, const char* colourToken);  // nullptr removes the dot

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

private:
    const design::ResolvedTheme& theme_;
    Typefaces faces_;
};

}  // namespace ms::ui_juce
