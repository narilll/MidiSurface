#include "ms/midi/MidiDecoder.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <initializer_list>
#include <vector>

using namespace ms::midi;

namespace {

struct Seen {
    MessageKind kind;
    int channel;
    int index;
    std::uint32_t value;
    std::uint8_t flags;
    std::vector<std::uint8_t> sysex;
    bool operator==(const Seen&) const = default;
};

Seen ev(MessageKind k, int ch, int idx, int v) {
    return {k, ch, idx, static_cast<std::uint32_t>(v), 0, {}};
}
Seen noteOn(int n, int v) { return ev(MessageKind::noteOn, 1, n, v); }
Seen cc(int n, int v) { return ev(MessageKind::controlChange, 1, n, v); }
Seen rt(int s) { return ev(MessageKind::realtime, 0, s, 0); }

std::vector<Seen> run(MidiDecoder& d, std::initializer_list<std::uint8_t> bytes) {
    std::vector<Seen> out;
    const std::vector<std::uint8_t> in(bytes);
    d.feed(in, [&](const MidiEvent& e) {
        Seen s{e.kind, e.channel.number, e.index, e.value, e.flags, {}};
        if (e.kind == MessageKind::sysEx) {
            s.value = e.sysex.totalSize;
            s.sysex.assign(e.sysex.data, e.sysex.data + e.sysex.size);
        }
        out.push_back(std::move(s));
    });
    return out;
}

using V = std::vector<Seen>;

}  // namespace

TEST_CASE("decoder vectors: running status and real-time", "[unit][midi][decoder]") {
    MidiDecoder d;
    SECTION("DEC-05 running status") {
        CHECK(run(d, {0x90, 0x3C, 0x64, 0x3E, 0x64}) == V{noteOn(60, 100), noteOn(62, 100)});
    }
    SECTION("DEC-06 real-time inside a message") {
        CHECK(run(d, {0xB0, 0xF8, 0x07, 0x64}) == V{rt(0xF8), cc(7, 100)});
    }
    SECTION("DEC-07 real-time between messages keeps running status") {
        CHECK(run(d, {0x90, 0x3C, 0x64, 0xFE, 0x3E, 0x64}) ==
              V{noteOn(60, 100), rt(0xFE), noteOn(62, 100)});
    }
    SECTION("DEC-14 undefined real-time ignored") {
        CHECK(run(d, {0xF9, 0xFD}).empty());
        CHECK(d.counters().ignored == 0);
    }
    SECTION("DEC-17 one-data-byte status") {
        CHECK(run(d, {0xC0, 0x05, 0x06}) ==
              V{ev(MessageKind::programChange, 1, 5, 0), ev(MessageKind::programChange, 1, 6, 0)});
    }
    SECTION("D11 note on velocity 0 is a note off") {
        CHECK(run(d, {0x90, 0x3C, 0x00}) == V{ev(MessageKind::noteOff, 1, 60, 0)});
    }
    SECTION("note off keeps release velocity, pitch bend joins 14 bits") {
        CHECK(run(d, {0x81, 0x3C, 0x20, 0xE2, 0x00, 0x40}) ==
              V{ev(MessageKind::noteOff, 2, 60, 0x20), ev(MessageKind::pitchBend, 3, 0, 8192)});
    }
}

TEST_CASE("decoder vectors: malformed streams and counters", "[unit][midi][decoder]") {
    MidiDecoder d;
    SECTION("DEC-09 orphan data") {
        CHECK(run(d, {0x3C, 0x64}).empty());
        CHECK(d.counters().orphanData == 2);
    }
    SECTION("DEC-10 incomplete message") {
        CHECK(run(d, {0x90, 0x3C, 0xB0, 0x07, 0x64}) == V{cc(7, 100)});
        CHECK(d.counters().incomplete == 1);
    }
    SECTION("DEC-11 undefined system common") {
        CHECK(run(d, {0x90, 0x3C, 0x64, 0xF3, 0x01, 0x3E, 0x64}) == V{noteOn(60, 100)});
        CHECK(d.counters().ignored == 1);
        CHECK(d.counters().orphanData == 2);
    }
    SECTION("DEC-12 stray EOX") {
        CHECK(run(d, {0xF7}).empty());
        CHECK(d.counters().strayEox == 1);
    }
    SECTION("DEC-15 split across calls") {
        CHECK(run(d, {0x90, 0x3C}).empty());
        CHECK(run(d, {0x64}) == V{noteOn(60, 100)});
    }
}

TEST_CASE("decoder vectors: SysEx", "[unit][midi][decoder]") {
    MidiDecoder d;
    SECTION("DEC-08 real-time inside SysEx") {
        auto got = run(d, {0xF0, 0x7D, 0x01, 0xF8, 0x02, 0xF7});
        REQUIRE(got.size() == 2);
        CHECK(got[0] == rt(0xF8));
        CHECK(got[1].kind == MessageKind::sysEx);
        CHECK(got[1].sysex == std::vector<std::uint8_t>{0x7D, 0x01, 0x02});
    }
    SECTION("DEC-13 channel status aborts SysEx") {
        CHECK(run(d, {0xF0, 0x7D, 0x01, 0x90, 0x3C, 0x64}) == V{noteOn(60, 100)});
        CHECK(d.counters().sysexAborted == 1);
    }
    SECTION("system common aborts SysEx") {
        CHECK(run(d, {0xF0, 0x01, 0xF6, 0xF7}).empty());
        CHECK(d.counters().sysexAborted == 1);
        CHECK(d.counters().strayEox == 1);
    }
    SECTION("DEC-16 oversize SysEx is truncated") {
        std::vector<std::uint8_t> in{0xF0};
        in.insert(in.end(), kSysExMaxBytes + 10, 0x11);
        in.push_back(0xF7);
        std::vector<MidiEvent> out;
        d.feed(in, [&](const MidiEvent& e) { out.push_back(e); });
        REQUIRE(out.size() == 1);
        CHECK(out[0].sysex.size == kSysExMaxBytes);
        CHECK(out[0].sysex.totalSize == kSysExMaxBytes + 10);
        CHECK((out[0].flags & static_cast<std::uint8_t>(EventFlag::truncated)) != 0);
    }
}
