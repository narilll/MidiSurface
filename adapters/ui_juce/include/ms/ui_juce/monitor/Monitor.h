#pragma once

#include "ms/ui_juce/UiDeps.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace ms::ui_juce {

// MIDI monitor window (R2-10): a DialogWindow on macOS, a full-window overlay on iOS; `anchor`
// is the view it opens from. Thread: main (message thread).
void showMonitor(const UiDeps& deps, juce::Component& anchor);

}  // namespace ms::ui_juce
