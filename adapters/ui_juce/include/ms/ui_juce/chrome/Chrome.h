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

// Button looks of the chrome, read by ChromeLookAndFeel from component properties:
//   "ms.variant": "primary" (accent fill), "secondary" (chrome fill, border), "tinted" (accent
//                 dim fill, accent text), "ghost" (no fill; toggled: pressed fill, accent text);
//                 absent: a raised rounded button in the button's own colours;
//   "ms.radius":  a radius token; absent: a pill (variants) or radius.md;
//   "ms.dot":     a colour token of the status dot drawn before the text.
void setLook(juce::Button& b, const char* variant, const char* radiusToken = nullptr);
void setDot(juce::Button& b, const char* colourToken);  // nullptr removes the dot

// The app's look: token colours for buttons, menus, alerts and scroll bars. Installed as the
// default look and feel by the composition root.
class ChromeLookAndFeel final : public juce::LookAndFeel_V4 {
public:
    explicit ChromeLookAndFeel(const design::ResolvedTheme& theme);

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
};

}  // namespace ms::ui_juce
