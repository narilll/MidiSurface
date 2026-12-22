#pragma once

#include "ms/foundation/SpscQueue.h"
#include "ms/midi/MidiDecoder.h"
#include "ms/midi/MidiEvent.h"
#include "ms/routing/MidiPorts.h"

namespace ms::routing {

// One per open input: decodes raw bytes on the midi-input thread into a queue that main drains.
// SysEx, Active Sensing (FE) and Reset (FF) are dropped; Clock, Start, Continue and Stop
// (F8, FA, FB, FC) are queued for the beat-repeat tempo.
class InputPipeline final : public RawMidiHandler {
public:
    void bytesReceived(std::span<const std::uint8_t> bytes,
                       foundation::TimePoint /*when*/) noexcept override {
        for (const std::uint8_t b : bytes) {
            if (const auto e = decoder_.feed(b)) {
                if (e->kind == midi::MessageKind::sysEx ||
                    (e->kind == midi::MessageKind::realtime &&
                     (e->index == 0xFE || e->index == 0xFF))) {
                    continue;
                }
                queue_.tryPush(*e);
            }
        }
    }

    // Main thread.
    [[nodiscard]] std::optional<midi::MidiEvent> pop() noexcept { return queue_.tryPop(); }

private:
    midi::MidiDecoder decoder_;
    foundation::SpscQueue<midi::MidiEvent, 1024> queue_;
};

}  // namespace ms::routing
