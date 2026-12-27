// The AUv3 entry point: the JUCE wrapper calls createPluginFilter for every instance the host
// creates. Only the plug-in target compiles this file; the plug-in code is in ms_app (src/plugin).
#include "plugin/PluginProcessor.h"

#include "ms/platform_apple/AppGroup.h"

#include <juce_audio_plugin_client/juce_audio_plugin_client.h>
#include <juce_core/juce_core.h>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    // Empty when the App Group is unavailable: the processor then keeps an own library.
    const auto group = juce::File::getContainerForSecurityApplicationGroupIdentifier(
        ms::platform_apple::resolveAppGroup(MS_APP_GROUP_ID));
    return new ms::app::PluginProcessor(
        group == juce::File() ? std::filesystem::path{}
                              : std::filesystem::path(group.getFullPathName().toStdString()));
}
