#include "ms/midi/MidiEvent.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <string>
#include <type_traits>
#include <vector>

using ms::foundation::ErrorCategory;
using namespace ms::midi;

namespace {

constexpr Channel ch(int n) { return Channel{static_cast<std::uint8_t>(n)}; }
constexpr std::uint8_t flag(EventFlag f) { return static_cast<std::uint8_t>(f); }

// A rejected factory call: ErrorCategory::midi, its code, and the offending field as path.
template <class R>
void requireRejected(const R& r, const std::string& code, const std::string& path) {
    REQUIRE_FALSE(r.ok());
    CHECK(r.error().category == ErrorCategory::midi);
    CHECK(r.error().code == code);
    CHECK(r.error().path == path);
}

}  // namespace

TEST_CASE("Channel 17 is rejected", "[unit][midi]") {
    requireRejected(MidiEvent::noteOn(ch(17), 60, 100), "midi.channel_out_of_range", "channel");
    requireRejected(MidiEvent::pitchBend(ch(17), 8192), "midi.channel_out_of_range", "channel");
}

TEST_CASE("cc number 128 is rejected", "[unit][midi]") {
    requireRejected(MidiEvent::controlChange(ch(1), 128, 0), "midi.controller_out_of_range",
                    "controller");
}

TEST_CASE("MidiEvent is trivially copyable", "[unit][midi]") {
    STATIC_REQUIRE(std::is_trivially_copyable_v<MidiEvent>);
}

TEST_CASE("The sysex size limit equals the specification", "[unit][midi]") {
    CHECK(kSysExMaxBytes == 4096U);
}

TEST_CASE("noteOn builds an event and rejects invalid input", "[unit][midi]") {
    const auto r = MidiEvent::noteOn(ch(10), 36, 127);
    REQUIRE(r.ok());
    const MidiEvent& e = r.value();
    CHECK(e.kind == MessageKind::noteOn);
    CHECK(e.channel.number == 10);
    CHECK(e.index == 36);
    CHECK(e.value == 127U);
    CHECK(e.bits == 7);
    CHECK(e.flags == 0);

    CHECK(MidiEvent::noteOn(ch(1), 0, 1).ok());
    CHECK(MidiEvent::noteOn(ch(16), 127, 1).ok());
    requireRejected(MidiEvent::noteOn(ch(17), 60, 100), "midi.channel_out_of_range", "channel");
    requireRejected(MidiEvent::noteOn(ch(0), 60, 100), "midi.channel_out_of_range", "channel");
    requireRejected(MidiEvent::noteOn(ch(1), 128, 100), "midi.note_out_of_range", "note");
    requireRejected(MidiEvent::noteOn(ch(1), -1, 100), "midi.note_out_of_range", "note");
    requireRejected(MidiEvent::noteOn(ch(1), 60, 0), "midi.velocity_out_of_range",
                    "velocity");  // velocity 0 is a noteOff
    requireRejected(MidiEvent::noteOn(ch(1), 60, 128), "midi.velocity_out_of_range", "velocity");
}

TEST_CASE("noteOff builds an event and rejects invalid input", "[unit][midi]") {
    const auto r = MidiEvent::noteOff(ch(1), 60, 64);
    REQUIRE(r.ok());
    CHECK(r.value().kind == MessageKind::noteOff);
    CHECK(r.value().channel.number == 1);
    CHECK(r.value().index == 60);
    CHECK(r.value().value == 64U);
    CHECK(r.value().bits == 7);

    CHECK(MidiEvent::noteOff(ch(1), 60, 0).ok());  // release velocity 0 is allowed
    requireRejected(MidiEvent::noteOff(ch(17), 60, 64), "midi.channel_out_of_range", "channel");
    requireRejected(MidiEvent::noteOff(ch(1), 128, 64), "midi.note_out_of_range", "note");
    requireRejected(MidiEvent::noteOff(ch(1), 60, 128), "midi.velocity_out_of_range", "velocity");
    requireRejected(MidiEvent::noteOff(ch(1), 60, -1), "midi.velocity_out_of_range", "velocity");
}

TEST_CASE("polyPressure builds an event and rejects invalid input", "[unit][midi]") {
    const auto r = MidiEvent::polyPressure(ch(3), 61, 0);
    REQUIRE(r.ok());
    CHECK(r.value().kind == MessageKind::polyPressure);
    CHECK(r.value().channel.number == 3);
    CHECK(r.value().index == 61);
    CHECK(r.value().value == 0U);
    CHECK(r.value().bits == 7);

    CHECK(MidiEvent::polyPressure(ch(3), 127, 127).ok());
    requireRejected(MidiEvent::polyPressure(ch(0), 61, 1), "midi.channel_out_of_range", "channel");
    requireRejected(MidiEvent::polyPressure(ch(3), 128, 1), "midi.note_out_of_range", "note");
    requireRejected(MidiEvent::polyPressure(ch(3), 61, 128), "midi.pressure_out_of_range",
                    "pressure");
}

TEST_CASE("controlChange builds an event and rejects invalid input", "[unit][midi]") {
    const auto r = MidiEvent::controlChange(ch(1), 7, 100);
    REQUIRE(r.ok());
    CHECK(r.value().kind == MessageKind::controlChange);
    CHECK(r.value().channel.number == 1);
    CHECK(r.value().index == 7);
    CHECK(r.value().value == 100U);
    CHECK(r.value().bits == 7);

    CHECK(MidiEvent::controlChange(ch(16), 127, 127).ok());
    CHECK(MidiEvent::controlChange(ch(1), 0, 0).ok());
    requireRejected(MidiEvent::controlChange(ch(17), 7, 100), "midi.channel_out_of_range",
                    "channel");
    requireRejected(MidiEvent::controlChange(ch(1), 128, 100), "midi.controller_out_of_range",
                    "controller");  // cc number 128
    requireRejected(MidiEvent::controlChange(ch(1), -1, 100), "midi.controller_out_of_range",
                    "controller");
    requireRejected(MidiEvent::controlChange(ch(1), 7, 128), "midi.value_out_of_range", "value");
    requireRejected(MidiEvent::controlChange(ch(1), 7, -1), "midi.value_out_of_range", "value");
}

TEST_CASE("controlChange14 builds an event and rejects invalid input", "[unit][midi]") {
    const auto r = MidiEvent::controlChange14(ch(2), 1, 16383);
    REQUIRE(r.ok());
    CHECK(r.value().kind == MessageKind::controlChange14);
    CHECK(r.value().channel.number == 2);
    CHECK(r.value().index == 1);
    CHECK(r.value().value == 16383U);
    CHECK(r.value().bits == 14);
    CHECK(r.value().flags == 0);

    const auto pending = MidiEvent::controlChange14(ch(2), 31, 0, EventFlag::lsbPending);
    REQUIRE(pending.ok());
    CHECK(pending.value().flags == flag(EventFlag::lsbPending));

    requireRejected(MidiEvent::controlChange14(ch(17), 1, 0), "midi.channel_out_of_range",
                    "channel");
    requireRejected(MidiEvent::controlChange14(ch(2), 32, 0), "midi.controller_out_of_range",
                    "controller");  // MSB is 0-31
    requireRejected(MidiEvent::controlChange14(ch(2), -1, 0), "midi.controller_out_of_range",
                    "controller");
    requireRejected(MidiEvent::controlChange14(ch(2), 1, 16384), "midi.value_out_of_range",
                    "value");
    requireRejected(MidiEvent::controlChange14(ch(2), 1, -1), "midi.value_out_of_range", "value");
    requireRejected(MidiEvent::controlChange14(ch(2), 1, 0, EventFlag::dataIncrement),
                    "midi.flags_invalid", "flags");
    requireRejected(MidiEvent::controlChange14(ch(2), 1, 0, EventFlag::truncated),
                    "midi.flags_invalid", "flags");
}

TEST_CASE("programChange builds an event and rejects invalid input", "[unit][midi]") {
    const auto r = MidiEvent::programChange(ch(5), 127);
    REQUIRE(r.ok());
    CHECK(r.value().kind == MessageKind::programChange);
    CHECK(r.value().channel.number == 5);
    CHECK(r.value().index == 127);
    CHECK(r.value().value == 0U);
    CHECK(r.value().bits == 7);

    CHECK(MidiEvent::programChange(ch(5), 0).ok());
    requireRejected(MidiEvent::programChange(ch(0), 1), "midi.channel_out_of_range", "channel");
    requireRejected(MidiEvent::programChange(ch(5), 128), "midi.program_out_of_range", "program");
    requireRejected(MidiEvent::programChange(ch(5), -1), "midi.program_out_of_range", "program");
}

TEST_CASE("channelPressure builds an event and rejects invalid input", "[unit][midi]") {
    const auto r = MidiEvent::channelPressure(ch(16), 99);
    REQUIRE(r.ok());
    CHECK(r.value().kind == MessageKind::channelPressure);
    CHECK(r.value().channel.number == 16);
    CHECK(r.value().index == 0);
    CHECK(r.value().value == 99U);
    CHECK(r.value().bits == 7);

    requireRejected(MidiEvent::channelPressure(ch(17), 1), "midi.channel_out_of_range", "channel");
    requireRejected(MidiEvent::channelPressure(ch(1), 128), "midi.pressure_out_of_range",
                    "pressure");
    requireRejected(MidiEvent::channelPressure(ch(1), -1), "midi.pressure_out_of_range",
                    "pressure");
}

TEST_CASE("pitch bend value keeps 14 bits", "[unit][midi]") {
    const auto centre = MidiEvent::pitchBend(ch(1), 8192);
    REQUIRE(centre.ok());
    CHECK(centre.value().kind == MessageKind::pitchBend);
    CHECK(centre.value().index == 0);
    CHECK(centre.value().value == 8192U);
    CHECK(centre.value().bits == 14);

    const auto top = MidiEvent::pitchBend(ch(16), 16383);
    REQUIRE(top.ok());
    CHECK(top.value().value == 16383U);  // not cut to 7 bits
    CHECK(top.value().channel.number == 16);
    CHECK(MidiEvent::pitchBend(ch(1), 0).ok());

    requireRejected(MidiEvent::pitchBend(ch(17), 8192), "midi.channel_out_of_range", "channel");
    requireRejected(MidiEvent::pitchBend(ch(1), 16384), "midi.value_out_of_range", "value");
    requireRejected(MidiEvent::pitchBend(ch(1), -1), "midi.value_out_of_range", "value");
}

TEST_CASE("MidiEvent carries its bit depth", "[unit][midi]") {
    const auto bits = [](const MidiEvent::Made& made) {
        REQUIRE(made.ok());
        return made.value().bits;
    };
    CHECK(bits(MidiEvent::noteOn(ch(1), 60, 100)) == 7);
    CHECK(bits(MidiEvent::controlChange(ch(1), 7, 100)) == 7);
    CHECK(bits(MidiEvent::controlChange14(ch(1), 7, 100)) == 14);
    CHECK(bits(MidiEvent::pitchBend(ch(1), 100)) == 14);
    CHECK(bits(MidiEvent::nrpn(ch(1), 1, 100, 7)) == 7);
    CHECK(bits(MidiEvent::nrpn(ch(1), 1, 100, 14)) == 14);
    CHECK(bits(MidiEvent::rpn(ch(1), 1, 100, 7)) == 7);
    CHECK(bits(MidiEvent::rpn(ch(1), 1, 100, 14)) == 14);
}

namespace {

using ParameterFactory = MidiEvent::Made (*)(Channel, int, int, int, EventFlag);

void checkParameterFactoryBuilds(MessageKind kind, ParameterFactory make) {
    const auto seven = make(ch(4), 16383, 127, 7, EventFlag::none);  // 16383 is RPN null
    REQUIRE(seven.ok());
    CHECK(seven.value().kind == kind);
    CHECK(seven.value().channel.number == 4);
    CHECK(seven.value().index == 16383);
    CHECK(seven.value().value == 127U);
    CHECK(seven.value().bits == 7);

    const auto fourteen = make(ch(4), 0, 16383, 14, EventFlag::none);
    REQUIRE(fourteen.ok());
    CHECK(fourteen.value().value == 16383U);

    const auto inc = make(ch(4), 5, 0, 14, EventFlag::dataIncrement);
    REQUIRE(inc.ok());
    CHECK(inc.value().flags == flag(EventFlag::dataIncrement));
    CHECK(make(ch(4), 5, 0, 14, EventFlag::dataDecrement).ok());
}

// ASM-07: the event of CC 6 on a selected NRPN/RPN is 14-bit and carries lsbPending.
void checkParameterFactoryLsbPending(ParameterFactory make) {
    const auto pending = make(ch(1), 1029, 8960, 14, EventFlag::lsbPending);
    REQUIRE(pending.ok());
    CHECK(pending.value().flags == flag(EventFlag::lsbPending));
    CHECK(pending.value().value == 8960U);
    CHECK(pending.value().bits == 14);
}

void checkParameterFactoryRejects(ParameterFactory make) {
    requireRejected(make(ch(0), 5, 1, 7, EventFlag::none), "midi.channel_out_of_range", "channel");
    requireRejected(make(ch(4), 16384, 1, 7, EventFlag::none), "midi.parameter_out_of_range",
                    "parameter");
    requireRejected(make(ch(4), -1, 1, 7, EventFlag::none), "midi.parameter_out_of_range",
                    "parameter");
    requireRejected(make(ch(4), 5, 128, 7, EventFlag::none), "midi.value_out_of_range",
                    "value");  // 7-bit limit
    requireRejected(make(ch(4), 5, 16384, 14, EventFlag::none), "midi.value_out_of_range", "value");
    requireRejected(make(ch(4), 5, -1, 14, EventFlag::none), "midi.value_out_of_range", "value");
    requireRejected(make(ch(4), 5, 1, 8, EventFlag::none), "midi.bits_invalid", "bits");
    requireRejected(make(ch(4), 5, 1, 32, EventFlag::none), "midi.bits_invalid", "bits");
    requireRejected(make(ch(4), 5, 1, 7, EventFlag::lsbPending), "midi.flags_invalid", "flags");
    requireRejected(make(ch(4), 5, 1, 14, EventFlag::dataIncrement), "midi.value_out_of_range",
                    "value");
    requireRejected(make(ch(4), 5, 1, 7, EventFlag::dataDecrement), "midi.bits_invalid", "bits");
    requireRejected(make(ch(4), 5, 0, 7, EventFlag::dataIncrement), "midi.bits_invalid", "bits");
    requireRejected(make(ch(4), 5, 0, 7, EventFlag::dataDecrement), "midi.bits_invalid", "bits");
    requireRejected(make(ch(4), 5, 1, 14, EventFlag::dataDecrement), "midi.value_out_of_range",
                    "value");
    requireRejected(make(ch(4), 5, 1, 7, EventFlag::truncated), "midi.flags_invalid", "flags");
}

}  // namespace

TEST_CASE("nrpn builds an event and rejects invalid input", "[unit][midi]") {
    checkParameterFactoryBuilds(MessageKind::nrpn, &MidiEvent::nrpn);
    checkParameterFactoryLsbPending(&MidiEvent::nrpn);
    checkParameterFactoryRejects(&MidiEvent::nrpn);
}

TEST_CASE("rpn builds an event and rejects invalid input", "[unit][midi]") {
    checkParameterFactoryBuilds(MessageKind::rpn, &MidiEvent::rpn);
    checkParameterFactoryLsbPending(&MidiEvent::rpn);
    checkParameterFactoryRejects(&MidiEvent::rpn);
}

TEST_CASE("sysEx builds an event", "[unit][midi]") {
    const std::vector<std::uint8_t> bytes{0x7E, 0x00, 0x09, 0x7F};

    const auto r = MidiEvent::sysEx(bytes.data(), 4, 4);
    REQUIRE(r.ok());
    const MidiEvent& e = r.value();
    CHECK(e.kind == MessageKind::sysEx);
    CHECK(e.channel.number == 0);
    CHECK(e.index == 0);
    CHECK(e.value == 0U);
    CHECK(e.bits == 7);
    CHECK(e.flags == 0);
    CHECK(e.sysex.data == bytes.data());
    CHECK(e.sysex.size == 4U);
    CHECK(e.sysex.totalSize == 4U);
}

TEST_CASE("sysEx marks a longer received message as truncated", "[unit][midi]") {
    const std::vector<std::uint8_t> bytes{0x7E, 0x00, 0x09, 0x01};
    const auto cut = MidiEvent::sysEx(bytes.data(), 4, 10);  // received longer than the buffer
    REQUIRE(cut.ok());
    CHECK(cut.value().flags == flag(EventFlag::truncated));
    CHECK(cut.value().sysex.size == 4U);
    CHECK(cut.value().sysex.totalSize == 10U);

    const auto empty = MidiEvent::sysEx(nullptr, 0, 0);
    REQUIRE(empty.ok());
    CHECK(empty.value().sysex.size == 0U);

    const std::vector<std::uint8_t> full(kSysExMaxBytes, 0x01);
    CHECK(MidiEvent::sysEx(full.data(), kSysExMaxBytes, kSysExMaxBytes + 10).ok());
}

TEST_CASE("sysEx rejects invalid input", "[unit][midi]") {
    const std::vector<std::uint8_t> bytes{0x7E, 0x00, 0x09, 0x01};
    const std::vector<std::uint8_t> over(kSysExMaxBytes + 1, 0x01);
    requireRejected(MidiEvent::sysEx(over.data(), kSysExMaxBytes + 1, kSysExMaxBytes + 1),
                    "midi.size_out_of_range", "size");
    requireRejected(MidiEvent::sysEx(bytes.data(), 4, 3), "midi.total_size_invalid", "totalSize");
    requireRejected(MidiEvent::sysEx(nullptr, 1, 1), "midi.data_missing", "data");

    const std::vector<std::uint8_t> bad{0x01, 0x80};
    requireRejected(MidiEvent::sysEx(bad.data(), 2, 2), "midi.data_not_7bit", "data");
    const std::vector<std::uint8_t> eox{0x01, 0xF7};
    requireRejected(MidiEvent::sysEx(eox.data(), 2, 2), "midi.data_not_7bit", "data");
}

TEST_CASE("realtime builds an event and rejects invalid input", "[unit][midi]") {
    for (const int status : {0xF8, 0xFA, 0xFB, 0xFC, 0xFE, 0xFF}) {
        const auto r = MidiEvent::realtime(status);
        REQUIRE(r.ok());
        CHECK(r.value().kind == MessageKind::realtime);
        CHECK(r.value().channel.number == 0);
        CHECK(r.value().index == status);
        CHECK(r.value().value == 0U);
        CHECK(r.value().bits == 7);
    }
    for (const int status : {0xF9, 0xFD, 0xF7, 0x90, 0x00, 0x100, -1}) {
        requireRejected(MidiEvent::realtime(status), "midi.status_invalid", "status");
    }
}
