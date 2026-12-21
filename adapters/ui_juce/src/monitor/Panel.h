#pragma once

#include "ms/design/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace ms::ui_juce {

// Shows `content` as a panel named `title` of the window that holds `anchor`: on macOS a
// non-modal window of its own with a close button, on iOS an overlay over the whole window with
// a close button in its header. The panel deletes itself when closed or when that window is
// deleted, so what `content` references needs to outlive the main window only. A panel with the
// same title already open is brought to the front instead (and `content` dropped).
// `size` is the initial content size (macOS). Thread: main (message thread).
void showPanel(juce::Component& anchor, const juce::String& title,
               std::unique_ptr<juce::Component> content, juce::Rectangle<int> size,
               const design::ResolvedTheme& theme);

}  // namespace ms::ui_juce
