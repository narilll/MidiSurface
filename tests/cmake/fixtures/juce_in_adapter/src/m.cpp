// JUCE headers must be SYSTEM here, so the full warning set of the project stays quiet.
#include <juce_core/juce_core.h>

int ms_juce_anchor() { return static_cast<int>(juce::String("a").length()); }
