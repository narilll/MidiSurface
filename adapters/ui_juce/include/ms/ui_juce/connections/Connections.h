#pragma once

#include "ms/application/AppFacade.h"
#include "ms/design/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace ms::ui_juce {

// Input and output pickers with status in a CallOutBox pointing at `anchor` (WP-12). Thread: main.
void showConnections(application::AppFacade& facade, const design::ResolvedTheme& theme,
                     juce::Component& anchor);

}  // namespace ms::ui_juce
