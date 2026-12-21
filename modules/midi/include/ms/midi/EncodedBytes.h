#pragma once

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>

namespace ms::midi {

// MIDI_SPEC.md §15.3: 512 SysEx data bytes plus F0 and F7.
inline constexpr std::size_t kEncodedBytesCapacity = 514;

// The wire bytes of one MidiEvent (MIDI_SPEC.md §4.1): an inline buffer, so building and copying
// one never allocates. One value is one MidiSender::send span.
class EncodedBytes {
public:
    [[nodiscard]] std::span<const std::uint8_t> bytes() const noexcept {
        return {bytes_.data(), size_};
    }
    [[nodiscard]] std::size_t size() const noexcept { return size_; }

    // Appends one byte; the caller stays within kEncodedBytesCapacity (asserted in debug builds).
    void push(std::uint8_t byte) noexcept {
        assert(size_ < kEncodedBytesCapacity);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-constant-array-index): bounded by the assert
        bytes_[size_++] = byte;
    }

private:
    std::array<std::uint8_t, kEncodedBytesCapacity> bytes_{};
    std::size_t size_ = 0;
};

}  // namespace ms::midi
