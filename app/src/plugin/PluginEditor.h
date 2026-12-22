#pragma once

#include "ModeRoot.h"
#include "PluginProcessor.h"

#include "ms/ui_juce/chrome/Chrome.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace ms::app {

// The plug-in window: a ModeRoot over the instance's facade. Its look and feel is its own (never
// the process default, which other instances and the host share). Starts in whatever mode the
// facade is in: Performance with a restored session, Library with none. Resizable, default
// 960 x 600, minimum 480 x 320. Thread: main.
class PluginEditor final : public juce::AudioProcessorEditor {
public:
    static constexpr int kDefaultWidth = 960;
    static constexpr int kDefaultHeight = 600;
    static constexpr int kMinWidth = 480;
    static constexpr int kMinHeight = 320;

    explicit PluginEditor(PluginProcessor& processor);
    ~PluginEditor() override;
    PluginEditor(const PluginEditor&) = delete;
    PluginEditor& operator=(const PluginEditor&) = delete;
    PluginEditor(PluginEditor&&) = delete;
    PluginEditor& operator=(PluginEditor&&) = delete;

    void resized() override;

private:
    PluginProcessor& processor_;
    ui_juce::MsLookAndFeel look_;  // before modeRoot_: the views are gone before it is
    ModeRoot modeRoot_;
    juce::VBlankAttachment vblank_;  // tells the processor the display runs (it then stops framing)
};

}  // namespace ms::app
