#pragma once

#include "ms/application/KeepAwake.h"

namespace ms::ui_juce {

// juce::Desktop::setScreenSaverEnabled (WP-11). Thread: main.
class JuceKeepAwake final : public application::KeepAwake {
public:
    void setKeepAwake(bool on) override;
};

}  // namespace ms::ui_juce
