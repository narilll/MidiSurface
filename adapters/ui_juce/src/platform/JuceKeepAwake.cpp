#include "ms/ui_juce/platform/JuceKeepAwake.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace ms::ui_juce {

void JuceKeepAwake::setKeepAwake(bool on) {
    juce::Desktop::getInstance().setScreenSaverEnabled(!on);
}

}  // namespace ms::ui_juce
