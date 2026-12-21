#include "ms/midi/MidiDecoder.h"

namespace ms::midi {

namespace {

void bump(std::atomic<std::uint32_t>& c) noexcept { c.fetch_add(1, std::memory_order_relaxed); }

std::optional<MidiEvent> toOpt(MidiEvent::Made made) noexcept {
    if (!made.ok()) {
        return std::nullopt;
    }
    return std::move(made).value();
}

}  // namespace

void MidiDecoder::startChannelStatus(std::uint8_t s) noexcept {
    status_ = s;
    have_ = 0;
    const std::uint8_t hi = s & 0xF0;
    need_ = (hi == 0xC0 || hi == 0xD0) ? 1 : 2;
}

void MidiDecoder::discardIncomplete() noexcept {
    if (have_ > 0) {
        bump(incomplete_);
    }
    have_ = 0;
}

void MidiDecoder::abortSysEx() noexcept {
    if (inSysEx_) {
        bump(sysexAborted_);
        inSysEx_ = false;
    }
}

std::optional<MidiEvent> MidiDecoder::complete() noexcept {
    have_ = 0;
    const Channel ch{static_cast<std::uint8_t>((status_ & 0x0F) + 1)};
    const int d0 = data_[0];
    const int d1 = data_[1];
    switch (status_ & 0xF0) {
    case 0x80:
        return toOpt(MidiEvent::noteOff(ch, d0, d1));
    case 0x90:
        return toOpt(d1 == 0 ? MidiEvent::noteOff(ch, d0, 0) : MidiEvent::noteOn(ch, d0, d1));
    case 0xA0:
        return toOpt(MidiEvent::polyPressure(ch, d0, d1));
    case 0xB0:
        return toOpt(MidiEvent::controlChange(ch, d0, d1));
    case 0xC0:
        return toOpt(MidiEvent::programChange(ch, d0));
    case 0xD0:
        return toOpt(MidiEvent::channelPressure(ch, d0));
    default:
        return toOpt(MidiEvent::pitchBend(ch, d0 | (d1 << 7)));
    }
}

std::optional<MidiEvent> MidiDecoder::feed(std::uint8_t b) noexcept {
    if (b >= 0xF8) {  // D10: no state change
        if (b == 0xF9 || b == 0xFD) {
            return std::nullopt;
        }
        return toOpt(MidiEvent::realtime(b));
    }
    if (b < 0x80) {
        if (inSysEx_) {  // D5
            ++sysexTotal_;
            if (sysexSize_ < kSysExMaxBytes) {
                sysex_[sysexSize_++] = b;
            }
            return std::nullopt;
        }
        if (skip_ > 0) {
            --skip_;
            return std::nullopt;
        }
        if (status_ == 0) {  // D3
            bump(orphanData_);
            return std::nullopt;
        }
        data_[have_++] = b;  // D2
        return have_ == need_ ? complete() : std::nullopt;
    }
    skip_ = 0;
    if (b < 0xF0) {  // D1, D9
        abortSysEx();
        discardIncomplete();
        startChannelStatus(b);
        return std::nullopt;
    }
    if (b == 0xF0) {  // D4, D9
        abortSysEx();
        discardIncomplete();
        status_ = 0;
        inSysEx_ = true;
        sysexSize_ = 0;
        sysexTotal_ = 0;
        return std::nullopt;
    }
    if (b == 0xF7) {
        if (!inSysEx_) {  // D7
            bump(strayEox_);
            return std::nullopt;
        }
        inSysEx_ = false;  // D6
        return toOpt(MidiEvent::sysEx(sysex_.data(), sysexSize_, sysexTotal_));
    }
    // D8: F1-F6
    abortSysEx();
    discardIncomplete();
    status_ = 0;
    skip_ = b == 0xF2 ? 2 : (b == 0xF1 || b == 0xF3) ? 1 : 0;
    bump(ignored_);
    return std::nullopt;
}

MidiDecoder::Counters MidiDecoder::counters() const noexcept {
    const auto r = std::memory_order_relaxed;
    return {incomplete_.load(r), orphanData_.load(r), ignored_.load(r), strayEox_.load(r),
            sysexAborted_.load(r)};
}

}  // namespace ms::midi
