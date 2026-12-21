#pragma once

#include "ms/design/Theme.h"
#include "ms/foundation/Geometry.h"
#include "ms/presentation/paint/DrawList.h"
#include "ms/presentation/paint/Scene.h"

#include <juce_graphics/juce_graphics.h>

namespace ms::ui_juce {

// DrawList and SurfaceScene onto juce::Graphics (WP-11). Thread: main (message thread).

[[nodiscard]] juce::Colour toColour(design::Rgba colour);
// Commands in control-local pt, translated by `origin`.
void renderDrawList(juce::Graphics& g, const presentation::DrawList& list,
                    foundation::Point origin);
// Background, then every control at its frame.
void renderScene(juce::Graphics& g, const presentation::SurfaceScene& scene);

}  // namespace ms::ui_juce
