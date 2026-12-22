// AUv3 spike (P0): throwaway editor, default LookAndFeel, no colour literals.
#pragma once
#include "PluginProcessor.h"

class SpikeEditor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit SpikeEditor(SpikeProcessor& p) : AudioProcessorEditor(p), proc(p) {
        label.setJustificationType(juce::Justification::topLeft);
        label.setMinimumHorizontalScale(1.0f);
        addAndMakeVisible(label);
        probe = proc.groupProbe();
        setSize(480, 220);
        startTimerHz(10);
        timerCallback();
    }
    void resized() override { label.setBounds(getLocalBounds().reduced(8)); }

private:
    void timerCallback() override {
        const auto packed = proc.lastBytes.load();
        const auto len = proc.lastLen.load();
        juce::String hex;
        for (int i = 0; i < juce::jmin(3, len); ++i)
            hex << juce::String::toHexString(static_cast<int>((packed >> (8 * i)) & 0xff))
                       .paddedLeft('0', 2)
                << ' ';
        label.setText("MidiSurface AUv3 spike\nhost BPM: " + juce::String(proc.bpm.load(), 2) +
                          "  playing: " + (proc.playing.load() ? "yes" : "no") + "\ninbound: " +
                          juce::String(proc.inbound.load()) + "  last: " + hex + "\n" + probe,
                      juce::dontSendNotification);
    }
    SpikeProcessor& proc;
    juce::Label label;
    juce::String probe;
};
