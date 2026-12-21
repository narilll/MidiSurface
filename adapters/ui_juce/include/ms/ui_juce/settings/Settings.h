#pragma once

#include "ms/ui_juce/UiDeps.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace ms::ui_juce {

// Settings screen (R2-10, UX-SET-01/-02): default endpoints, version, format version, licences;
// `anchor` is the view it opens from. Thread: main (message thread).
void showSettings(const UiDeps& deps, juce::Component& anchor);

}  // namespace ms::ui_juce
