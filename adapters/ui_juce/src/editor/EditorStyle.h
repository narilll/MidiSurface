#pragma once

#include "ms/design/Theme.h"
#include "ms/ui_juce/render/Render.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace ms::ui_juce::estyle {

// Token lookups and widget styling shared by the editor files. Thread: main.

inline juce::Colour col(const design::ResolvedTheme& t, const char* token) {
    return toColour(t.colour(token));
}
inline float num(const design::ResolvedTheme& t, const char* token) { return t.number(token); }
inline int px(const design::ResolvedTheme& t, const char* token) {
    return juce::roundToInt(t.number(token));
}
inline juce::Font font(const design::ResolvedTheme& t, const char* sizeToken, bool bold = false) {
    return juce::Font{
        juce::FontOptions{num(t, sizeToken), bold ? juce::Font::bold : juce::Font::plain}};
}

// Night Desk fields (§12.3): sunken wells with a printed outline; focus = an ivory outline.
inline void styleEditor(juce::TextEditor& e, const design::ResolvedTheme& t) {
    e.setColour(juce::TextEditor::backgroundColourId, col(t, "color.surface.sunken"));
    e.setColour(juce::TextEditor::textColourId, col(t, "color.text.primary"));
    e.setColour(juce::TextEditor::outlineColourId, col(t, "color.border.default"));
    e.setColour(juce::TextEditor::focusedOutlineColourId, col(t, "color.text.primary"));
    e.setColour(juce::TextEditor::highlightColourId, col(t, "color.surface.pressed"));
    e.setColour(juce::CaretComponent::caretColourId, col(t, "color.text.primary"));
    e.setFont(font(t, "type.size.sm"));
    e.setJustification(juce::Justification::centredLeft);
    e.setIndents(px(t, "space.3"), 0);
}

inline void styleCombo(juce::ComboBox& c, const design::ResolvedTheme& t) {
    c.setColour(juce::ComboBox::backgroundColourId, col(t, "color.surface.sunken"));
    c.setColour(juce::ComboBox::textColourId, col(t, "color.text.primary"));
    c.setColour(juce::ComboBox::arrowColourId, col(t, "color.text.secondary"));
    c.setColour(juce::ComboBox::outlineColourId, col(t, "color.border.default"));
    c.setColour(juce::ComboBox::focusedOutlineColourId, col(t, "color.text.primary"));
}

inline void styleLabel(juce::Label& l, const design::ResolvedTheme& t, const char* colourToken,
                       const char* sizeToken = "type.size.sm") {
    l.setColour(juce::Label::textColourId, col(t, colourToken));
    l.setFont(font(t, sizeToken));
}

inline void styleButton(juce::TextButton& b, const design::ResolvedTheme& t) {
    b.setColour(juce::TextButton::buttonColourId, col(t, "color.surface.raised"));
    b.setColour(juce::TextButton::buttonOnColourId, col(t, "color.surface.pressed"));
    b.setColour(juce::TextButton::textColourOffId, col(t, "color.text.primary"));
    b.setColour(juce::TextButton::textColourOnId, col(t, "color.text.primary"));
}

}  // namespace ms::ui_juce::estyle
