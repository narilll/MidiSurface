#include "ms/midi/MidiEvent.h"

#include <algorithm>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <utility>

namespace ms::midi {

namespace {

using foundation::Error;
using foundation::ErrorCategory;

constexpr int kMax7 = 127;
constexpr int kMax14 = 16383;

Error rejected(std::string code, std::string path, std::string message) {
    return Error{ErrorCategory::midi, std::move(code), std::move(message), std::move(path), {}};
}

bool inRange(int v, int lo, int hi) { return v >= lo && v <= hi; }

// An error when `v` is outside [lo, hi]; `field` names the parameter (it is also the path).
std::optional<Error> checkRange(int v, int lo, int hi, const char* field) {
    if (inRange(v, lo, hi)) {
        return std::nullopt;
    }
    return rejected(std::string{"midi."} + field + "_out_of_range", field,
                    std::string{field} + " " + std::to_string(v) + " is outside " +
                        std::to_string(lo) + ".." + std::to_string(hi));
}

std::optional<Error> checkChannel(Channel ch) { return checkRange(ch.number, 1, 16, "channel"); }

// The first error of the list, or nullopt (the error path may copy; the success path does not).
std::optional<Error> firstError(std::initializer_list<std::optional<Error>> checks) {
    const auto* it = std::ranges::find_if(checks, [](const auto& c) { return c.has_value(); });
    return it == checks.end() ? std::nullopt : *it;
}

std::optional<Error> checkFlag(EventFlag flag, EventFlag allowed1, EventFlag allowed2) {
    if (flag == EventFlag::none || flag == allowed1 || flag == allowed2) {
        return std::nullopt;
    }
    return rejected("midi.flags_invalid", "flags", "flag not allowed for this message kind");
}

// nrpn and rpn: lsbPending, increment and decrement are 14-bit events (MIDI_SPEC.md §3, §5.2).
std::optional<Error> checkParameterFlag(EventFlag flag, int bits) {
    if (flag == EventFlag::lsbPending && bits == 14) {
        return std::nullopt;
    }
    if ((flag == EventFlag::dataIncrement || flag == EventFlag::dataDecrement) && bits != 14) {
        return rejected("midi.bits_invalid", "bits", "an increment or decrement event has bits 14");
    }
    return checkFlag(flag, EventFlag::dataIncrement, EventFlag::dataDecrement);
}

// Parameters were range-checked by the caller, so the narrowing casts are exact.
MidiEvent build(MessageKind kind, Channel ch, int index, int value, int bits,
                EventFlag flag = EventFlag::none) {
    MidiEvent e;
    e.kind = kind;
    e.channel = ch;
    e.index = static_cast<std::uint16_t>(index);
    e.value = static_cast<std::uint32_t>(value);
    e.bits = static_cast<std::uint8_t>(bits);
    e.flags = static_cast<std::uint8_t>(flag);
    return e;
}

// Channel message with a 7-bit data value (velocity, pressure, controller value).
MidiEvent::Made channelMessage(MessageKind kind, Channel ch, int index, const char* indexField,
                               int value, const char* valueField, int minValue = 0) {
    if (auto err = firstError({checkChannel(ch), checkRange(index, 0, kMax7, indexField),
                               checkRange(value, minValue, kMax7, valueField)})) {
        return std::move(*err);
    }
    return build(kind, ch, index, value, 7);
}

MidiEvent::Made parameterMessage(MessageKind kind, Channel ch, int parameter, int value, int bits,
                                 EventFlag flag) {
    if (bits != 7 && bits != 14) {
        return rejected("midi.bits_invalid", "bits", "bits must be 7 or 14");
    }
    if (auto err = firstError({checkChannel(ch), checkRange(parameter, 0, kMax14, "parameter")})) {
        return std::move(*err);
    }
    if (auto err = firstError({checkRange(value, 0, bits == 7 ? kMax7 : kMax14, "value"),
                               checkParameterFlag(flag, bits)})) {
        return std::move(*err);
    }
    // an increment or decrement event carries no data value (MIDI_SPEC.md §5.2)
    if ((flag == EventFlag::dataIncrement || flag == EventFlag::dataDecrement) && value != 0) {
        return rejected("midi.value_out_of_range", "value",
                        "an increment or decrement event carries value 0");
    }
    return build(kind, ch, parameter, value, bits, flag);
}

}  // namespace

MidiEvent::Made MidiEvent::noteOn(Channel ch, int note, int velocity) {
    // velocity 0 is a noteOff (MIDI_SPEC.md §3)
    return channelMessage(MessageKind::noteOn, ch, note, "note", velocity, "velocity", 1);
}

MidiEvent::Made MidiEvent::noteOff(Channel ch, int note, int releaseVelocity) {
    return channelMessage(MessageKind::noteOff, ch, note, "note", releaseVelocity, "velocity");
}

MidiEvent::Made MidiEvent::polyPressure(Channel ch, int note, int pressure) {
    return channelMessage(MessageKind::polyPressure, ch, note, "note", pressure, "pressure");
}

MidiEvent::Made MidiEvent::controlChange(Channel ch, int controller, int value) {
    return channelMessage(MessageKind::controlChange, ch, controller, "controller", value, "value");
}

MidiEvent::Made MidiEvent::controlChange14(Channel ch, int msbController, int value,
                                           EventFlag flag) {
    if (auto err = firstError({checkChannel(ch), checkRange(msbController, 0, 31, "controller"),
                               checkRange(value, 0, kMax14, "value"),
                               checkFlag(flag, EventFlag::lsbPending, EventFlag::none)})) {
        return std::move(*err);
    }
    return build(MessageKind::controlChange14, ch, msbController, value, 14, flag);
}

MidiEvent::Made MidiEvent::programChange(Channel ch, int program) {
    if (auto err = firstError({checkChannel(ch), checkRange(program, 0, kMax7, "program")})) {
        return std::move(*err);
    }
    return build(MessageKind::programChange, ch, program, 0, 7);
}

MidiEvent::Made MidiEvent::channelPressure(Channel ch, int pressure) {
    if (auto err = firstError({checkChannel(ch), checkRange(pressure, 0, kMax7, "pressure")})) {
        return std::move(*err);
    }
    return build(MessageKind::channelPressure, ch, 0, pressure, 7);
}

MidiEvent::Made MidiEvent::pitchBend(Channel ch, int value) {
    if (auto err = firstError({checkChannel(ch), checkRange(value, 0, kMax14, "value")})) {
        return std::move(*err);
    }
    return build(MessageKind::pitchBend, ch, 0, value, 14);
}

MidiEvent::Made MidiEvent::nrpn(Channel ch, int parameter, int value, int bits, EventFlag flag) {
    return parameterMessage(MessageKind::nrpn, ch, parameter, value, bits, flag);
}

MidiEvent::Made MidiEvent::rpn(Channel ch, int parameter, int value, int bits, EventFlag flag) {
    return parameterMessage(MessageKind::rpn, ch, parameter, value, bits, flag);
}

MidiEvent::Made MidiEvent::sysEx(const std::uint8_t* data, std::uint32_t size,
                                 std::uint32_t totalSize) {
    if (size > kSysExMaxBytes) {
        return rejected("midi.size_out_of_range", "size", "sysex size exceeds kSysExMaxBytes");
    }
    if (totalSize < size) {
        return rejected("midi.total_size_invalid", "totalSize", "totalSize is below size");
    }
    if (size > 0 && data == nullptr) {
        return rejected("midi.data_missing", "data", "sysex data is null");
    }
    const std::span<const std::uint8_t> body{data, size};
    if (std::ranges::any_of(body, [](std::uint8_t b) { return b > kMax7; })) {  // also F7
        return rejected("midi.data_not_7bit", "data", "sysex byte above 127");
    }
    MidiEvent e;
    e.kind = MessageKind::sysEx;
    e.sysex = SysExView{data, size, totalSize};
    e.flags = static_cast<std::uint8_t>(totalSize > size ? EventFlag::truncated : EventFlag::none);
    return e;
}

MidiEvent::Made MidiEvent::realtime(int status) {
    switch (status) {
    case 0xF8:
    case 0xFA:
    case 0xFB:
    case 0xFC:
    case 0xFE:
    case 0xFF: {
        MidiEvent e;
        e.kind = MessageKind::realtime;
        e.index = static_cast<std::uint16_t>(status);
        return e;
    }
    default:
        return rejected("midi.status_invalid", "status",
                        "not a real-time status byte the model carries");
    }
}

}  // namespace ms::midi
