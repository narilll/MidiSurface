#pragma once

#include "ms/midi/MidiEvent.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <optional>
#include <span>

namespace ms::midi {

// MIDI_SPEC.md §4.2 (D1-D11). Byte-stream state machine, one per input endpoint. Accepts any byte
// split across calls, never allocates and never logs. Emits noteOn/noteOff, polyPressure,
// controlChange, programChange, channelPressure, pitchBend, sysEx and realtime; 14-bit CC and
// NRPN/RPN are the assemblers' job (§5). A sysEx event points into the decoder's buffer and is
// valid until the next byte is fed.
class MidiDecoder {
public:
    struct Counters {
        std::uint32_t incomplete = 0;
        std::uint32_t orphanData = 0;
        std::uint32_t ignored = 0;
        std::uint32_t strayEox = 0;
        std::uint32_t sysexAborted = 0;
    };

    // At most one event per byte.
    [[nodiscard]] std::optional<MidiEvent> feed(std::uint8_t byte) noexcept;

    template <class Sink>
    // Silenced: called once per event; forwarding would move from it
    // NOLINTNEXTLINE(cppcoreguidelines-missing-std-forward)
    void feed(std::span<const std::uint8_t> bytes, Sink&& sink) {
        for (const std::uint8_t b : bytes) {
            if (const auto e = feed(b)) {
                sink(*e);
            }
        }
    }

    [[nodiscard]] Counters counters() const noexcept;

private:
    [[nodiscard]] std::optional<MidiEvent> complete() noexcept;
    void startChannelStatus(std::uint8_t status) noexcept;
    void discardIncomplete() noexcept;
    void abortSysEx() noexcept;

    std::uint8_t status_ = 0;  // running status, 0 = none
    std::uint8_t have_ = 0;    // data bytes collected
    std::uint8_t need_ = 0;    // data bytes wanted by status_
    std::array<std::uint8_t, 2> data_{};
    std::uint8_t skip_ = 0;  // data bytes of an ignored system common message still to consume
    bool inSysEx_ = false;
    std::uint32_t sysexSize_ = 0;
    std::uint32_t sysexTotal_ = 0;
    std::array<std::uint8_t, kSysExMaxBytes> sysex_{};

    std::atomic<std::uint32_t> incomplete_{0};
    std::atomic<std::uint32_t> orphanData_{0};
    std::atomic<std::uint32_t> ignored_{0};
    std::atomic<std::uint32_t> strayEox_{0};
    std::atomic<std::uint32_t> sysexAborted_{0};
};

}  // namespace ms::midi
