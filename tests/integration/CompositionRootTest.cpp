#include "ms/app/CompositionRoot.h"

#include <catch2/catch_test_macros.hpp>
#include <juce_events/juce_events.h>

TEST_CASE("CompositionRoot constructs and shuts down cleanly", "[integration]") {
    // Not a JUCE application process: the test brings up the message manager itself.
    const juce::ScopedJuceInitialiser_GUI juce;
    {
        ms::app::CompositionRoot root{{.showMainWindow = false}};
        REQUIRE(root.hasMainWindow());
        REQUIRE_FALSE(root.mainWindowVisible());
        root.shutdown();
        REQUIRE_FALSE(root.hasMainWindow());
    }
}
