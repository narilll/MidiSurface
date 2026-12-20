#include "ms/app/CompositionRoot.h"

#include <catch2/catch_test_macros.hpp>
#include <juce_events/juce_events.h>

TEST_CASE("CompositionRoot constructs and shuts down cleanly", "[integration]") {
    // Not a JUCE application process: the test brings up the message manager itself. It needs a GUI
    // session with a screen, because the root opens the main window exactly as the application
    // does.
    const juce::ScopedJuceInitialiser_GUI juce;
    {
        const ms::app::CompositionRoot root;
        REQUIRE(root.mainWindowVisible());
    }  // the destructor is the shutdown; sanitizers and JUCE's leak detector watch it
}
