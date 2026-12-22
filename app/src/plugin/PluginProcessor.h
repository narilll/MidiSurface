#pragma once

#include "PluginRoot.h"

#include "ms/midi_host/HostClock.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>

namespace ms::app {

// The AUv3 MIDI processor of one plug-in instance (design auv3-design.md §2, §3, §4, §6). It owns a
// PluginRoot and bridges it to the host:
//  - processBlock (render thread) feeds the host's MIDI and a clock synthesised from its transport
//    to the HostMidiBackend and writes what the facade sent into the output buffer;
//  - a 30 Hz timer runs facade.frame() while no editor shows (or the library is shown);
//  - the host session holds a state blob: "MSAU", version u32, page u32, flags u32 (bit 0: base
//    present), base u64 (the hash of the project's file when this instance last loaded or saved
//    it), then the canonical project JSON (empty: the library was shown). getStateInformation
//    returns a cached blob refreshed on main (timer, about once a second, and whenever the host
//    asks from main); setStateInformation decodes on main, asynchronously.
// Everything but processBlock and getStateInformation runs on the main thread.
// Silenced: JUCE processor plus its async-update and timer mixins; JUCE bases are non-copyable
// NOLINTNEXTLINE(misc-multiple-inheritance,cppcoreguidelines-special-member-functions)
class PluginProcessor final : public juce::AudioProcessor,
                              private juce::AsyncUpdater,
                              private juce::Timer {
public:
    static constexpr std::uint32_t kBlobVersion = 1;
    static constexpr std::size_t kMaxPullPerBlock = 128;

    // `groupRoot`: the App Group container, empty when unavailable (PluginRoot).
    explicit PluginProcessor(const std::filesystem::path& groupRoot,
                             std::unique_ptr<application::AppPaths> fallbackPaths = nullptr);
    ~PluginProcessor() override;

    [[nodiscard]] PluginRoot& root() { return root_; }
    // The editor counts itself in and out (main thread); the timer drives frames while none shows.
    void editorOpened() { ++editors_; }
    void editorClosed() { --editors_; }

    const juce::String getName() const override { return "MidiSurface"; }
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int /*index*/) override {}
    const juce::String getProgramName(int /*index*/) override { return {}; }
    void changeProgramName(int /*index*/, const juce::String& /*name*/) override {}
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

private:
    void timerCallback() override;
    void handleAsyncUpdate() override;
    void refreshState();  // main thread: encode the open project into the cache
    void restoreState(const std::string& blob);

    PluginRoot root_;
    midi_host::HostClock hostClock_;  // render thread only
    int editors_ = 0;
    int ticksSinceRefresh_ = 0;

    std::mutex stateMutex_;  // guards cache_ and pending_
    std::string cache_;      // what getStateInformation returns
    std::string pending_;    // a blob set by the host, decoded on main
};

}  // namespace ms::app
