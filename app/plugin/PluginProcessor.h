// AUv3 spike (P0): throwaway processor. Sends a note per host beat, counts inbound MIDI, probes the
// App Group.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

class SpikeProcessor final : public juce::AudioProcessor {
public:
    SpikeProcessor();
    const juce::String getName() const override { return "MidiSurface"; }
    void prepareToPlay(double sampleRate, int) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override {}
    void setStateInformation(const void*, int) override {}

    std::atomic<double> bpm{0.0};
    std::atomic<bool> playing{false};
    std::atomic<int> inbound{0};
    std::atomic<int> lastLen{0};
    std::atomic<std::uint32_t> lastBytes{0};  // first 3 bytes packed
    juce::String groupProbe() const;

private:
    double rate{48000.0};
    double nextBeat{0.0};            // ppq of the next note-on while playing
    std::int64_t freeRunSamples{0};  // samples until the next note while stopped
    int noteOffIn{-1};               // samples until the pending note-off (-1 none)
    bool wasPlaying{false};
};
