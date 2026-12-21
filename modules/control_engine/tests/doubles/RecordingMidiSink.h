#pragma once

#include "ms/control_engine/MidiEventSink.h"
#include "ms/midi/Midi1Codec.h"

#include <cstdio>
#include <string>
#include <vector>

namespace ms::control_engine {

// Test double: keeps every message, and its wire bytes as "B0 40 7F" (MIDI_SPEC.md test vectors).
class RecordingMidiSink final : public MidiEventSink {
public:
    void send(const OutgoingMidi& message) noexcept override {
        messages.push_back(message);
        std::string text;
        if (const auto encoded = midi::Midi1Codec{}.encode(message.event); encoded.ok()) {
            for (const auto byte : encoded.value().bytes()) {
                char hex[4];
                std::snprintf(hex, sizeof hex, "%02X ", byte);
                text += hex;
            }
        }
        if (!text.empty()) {
            text.pop_back();
        }
        wire.push_back(text);
    }
    // All wire bytes since the last take, space-separated, then forgets them.
    std::string take() {
        std::string all;
        for (const auto& w : wire) {
            all += (all.empty() ? "" : " ") + w;
        }
        wire.clear();
        messages.clear();
        return all;
    }

    std::vector<OutgoingMidi> messages;
    std::vector<std::string> wire;
};

}  // namespace ms::control_engine
