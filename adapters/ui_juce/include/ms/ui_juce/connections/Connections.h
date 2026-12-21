#pragma once

#include "ms/application/AppFacade.h"
#include "ms/design/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace ms::ui_juce {

// The Connections sheet over the window of `anchor` (UI_UX_SPEC §9.1): the project's Output and
// Input with status and pickers, the network session and the other transports. Thread: main.
void showConnections(application::AppFacade& facade, const design::ResolvedTheme& theme,
                     juce::Component& anchor);

}  // namespace ms::ui_juce
