#include "ms/ui_juce/render/Render.h"

namespace ms::ui_juce {

juce::Colour toColour(design::Rgba colour) {
    return juce::Colour(colour.r, colour.g, colour.b, colour.a);
}

// ponytail: contract stub, WP-11 replaces it (renderDrawList, renderScene)

void renderDrawList(juce::Graphics& /*g*/, const presentation::DrawList& /*list*/,
                    foundation::Point /*origin*/) {}

void renderScene(juce::Graphics& /*g*/, const presentation::SurfaceScene& /*scene*/) {}

}  // namespace ms::ui_juce
