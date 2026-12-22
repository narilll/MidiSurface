#pragma once

#include "ms/ui_juce/chrome/Chrome.h"

namespace ms::app {

// The bundled faces (ADR-20), embedded from app/resources/fonts by juce_add_binary_data. Shared by
// the app's composition root and the plug-in editor.
ui_juce::Typefaces bundledTypefaces();

}  // namespace ms::app
