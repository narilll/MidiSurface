#include "PluginProcessor.h"

#include "PluginEditor.h"

SpikeProcessor::SpikeProcessor()
    : AudioProcessor(BusesProperties())  // MIDI effect: no audio buses
{}

void SpikeProcessor::prepareToPlay(double sampleRate, int) {
    rate = sampleRate;
    freeRunSamples = 0;
    noteOffIn = -1;
}

void SpikeProcessor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    audio.clear();
    for (const auto meta : midi) {
        const auto m = meta.getMessage();
        std::uint32_t packed = 0;
        const auto* d = m.getRawData();
        for (int i = 0; i < juce::jmin(3, m.getRawDataSize()); ++i)
            packed |= static_cast<std::uint32_t>(d[i]) << (8 * i);
        lastBytes.store(packed);
        lastLen.store(m.getRawDataSize());
        inbound.fetch_add(1);
    }
    midi.clear();  // no thru

    const int n = audio.getNumSamples();
    // pending note-off
    if (noteOffIn >= 0) {
        if (noteOffIn < n) {
            midi.addEvent(juce::MidiMessage::noteOff(1, 60), noteOffIn);
            noteOffIn = -1;
        } else
            noteOffIn -= n;
    }

    juce::Optional<double> hostBpm;
    bool isPlaying = false;
    juce::Optional<double> ppq;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            hostBpm = pos->getBpm();
            isPlaying = pos->getIsPlaying();
            ppq = pos->getPpqPosition();
        }
    bpm.store(hostBpm.hasValue() ? *hostBpm : 0.0);
    playing.store(isPlaying);

    const auto noteOn = [&](int offset) {
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), offset);
        const double beatSamples =
            rate * 60.0 / (hostBpm.hasValue() && *hostBpm > 0 ? *hostBpm : 120.0);
        noteOffIn = juce::jmax(1, static_cast<int>(beatSamples / 8.0)) + offset;  // 1/8 beat
        if (noteOffIn < n) {
            midi.addEvent(juce::MidiMessage::noteOff(1, 60), noteOffIn);
            noteOffIn = -1;
        } else
            noteOffIn -= n;
    };

    if (isPlaying && ppq.hasValue() && hostBpm.hasValue() && *hostBpm > 0) {
        const double blockBeats = n / (rate * 60.0 / *hostBpm);
        if (!wasPlaying)
            nextBeat = std::ceil(*ppq - 1e-9);
        if (nextBeat >= *ppq && nextBeat < *ppq + blockBeats) {
            noteOn(static_cast<int>((nextBeat - *ppq) * (rate * 60.0 / *hostBpm)));
            nextBeat += 1.0;
        } else if (nextBeat < *ppq - 1.0)
            nextBeat = std::ceil(*ppq);  // transport jumped
    } else if (!isPlaying) {
        freeRunSamples -= n;
        if (freeRunSamples <= 0) {
            noteOn(0);
            freeRunSamples = static_cast<std::int64_t>(rate * 0.5);
        }
    }
    wasPlaying = isPlaying;
}

juce::String SpikeProcessor::groupProbe() const {
    // ponytail: spike only; group id passed in by CMake as MS_APP_GROUP_ID.
    const auto dir = juce::File::getContainerForSecurityApplicationGroupIdentifier(MS_APP_GROUP_ID);
    if (dir == juce::File())
        return "group FAIL: no container for " MS_APP_GROUP_ID;
    const auto f = dir.getChildFile("probe-plugin.txt");
    if (!f.replaceWithText("probe " + juce::Time::getCurrentTime().toString(true, true)))
        return "group FAIL: write " + f.getFullPathName();
    if (f.loadFileAsString().isEmpty())
        return "group FAIL: read " + f.getFullPathName();
    const auto app = dir.getChildFile("probe-app.txt");
    return "group OK " + dir.getFullPathName() +
           (app.existsAsFile() ? " | app file: " + app.loadFileAsString() : " | no app file");
}

juce::AudioProcessorEditor* SpikeProcessor::createEditor() { return new SpikeEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SpikeProcessor(); }
