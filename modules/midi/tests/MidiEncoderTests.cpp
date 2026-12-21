#include "CountingAllocator.h"

#include "ms/midi/Midi1Codec.h"
#include "ms/midi/MidiCodec.h"
#include "ms/midi/MidiEncoder.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

using ms::foundation::AllocationScope;
using ms::foundation::ErrorCategory;
using namespace ms::midi;

namespace {

constexpr Channel ch(int n) { return Channel{static_cast<std::uint8_t>(n)}; }

using Bytes = std::vector<std::uint8_t>;

Bytes toVector(const EncodedBytes& e) {
    const auto b = e.bytes();
    return {b.begin(), b.end()};
}

// The event from the factory encodes, through the encoder and through the codec, to `expected`.
void checkVector(const MidiEvent::Made& made, const Bytes& expected) {
    REQUIRE(made.ok());
    const auto viaEncoder = MidiEncoder{}.encode(made.value());
    REQUIRE(viaEncoder.ok());
    CHECK(toVector(viaEncoder.value()) == expected);

    const Midi1Codec codec;
    const MidiCodec& strategy = codec;
    const auto viaCodec = strategy.encode(made.value());
    REQUIRE(viaCodec.ok());
    CHECK(toVector(viaCodec.value()) == expected);
}

}  // namespace

TEST_CASE("ENC-01 noteOn ch 1, note 60, vel 100", "[unit][midi]") {
    checkVector(MidiEvent::noteOn(ch(1), 60, 100), {0x90, 0x3C, 0x64});
}
TEST_CASE("ENC-02 noteOn ch 10, note 36, vel 127", "[unit][midi]") {
    checkVector(MidiEvent::noteOn(ch(10), 36, 127), {0x99, 0x24, 0x7F});
}
TEST_CASE("ENC-03 noteOn ch 16, note 127, vel 1", "[unit][midi]") {
    checkVector(MidiEvent::noteOn(ch(16), 127, 1), {0x9F, 0x7F, 0x01});
}
TEST_CASE("ENC-04 noteOff ch 1, note 60, vel 64", "[unit][midi]") {
    checkVector(MidiEvent::noteOff(ch(1), 60, 64), {0x80, 0x3C, 0x40});
}
TEST_CASE("ENC-05 noteOff ch 10, note 36, vel 64", "[unit][midi]") {
    checkVector(MidiEvent::noteOff(ch(10), 36, 64), {0x89, 0x24, 0x40});
}
TEST_CASE("ENC-08 controlChange ch 1, cc 7, 100", "[unit][midi]") {
    checkVector(MidiEvent::controlChange(ch(1), 7, 100), {0xB0, 0x07, 0x64});
}
TEST_CASE("ENC-09 controlChange ch 2, cc 74, 0", "[unit][midi]") {
    checkVector(MidiEvent::controlChange(ch(2), 74, 0), {0xB1, 0x4A, 0x00});
}
TEST_CASE("ENC-10 controlChange ch 16, cc 127, 127", "[unit][midi]") {
    checkVector(MidiEvent::controlChange(ch(16), 127, 127), {0xBF, 0x7F, 0x7F});
}
TEST_CASE("ENC-16 programChange ch 1, program 5", "[unit][midi]") {
    checkVector(MidiEvent::programChange(ch(1), 5), {0xC0, 0x05});
}
TEST_CASE("ENC-17 programChange ch 16, program 127", "[unit][midi]") {
    checkVector(MidiEvent::programChange(ch(16), 127), {0xCF, 0x7F});
}
TEST_CASE("ENC-18 channelPressure ch 1, 64", "[unit][midi]") {
    checkVector(MidiEvent::channelPressure(ch(1), 64), {0xD0, 0x40});
}
TEST_CASE("ENC-19 channelPressure ch 10, 0", "[unit][midi]") {
    checkVector(MidiEvent::channelPressure(ch(10), 0), {0xD9, 0x00});
}
TEST_CASE("ENC-20 pitchBend ch 1, 8192", "[unit][midi]") {
    checkVector(MidiEvent::pitchBend(ch(1), 8192), {0xE0, 0x00, 0x40});
}
TEST_CASE("ENC-21 pitchBend ch 1, 0", "[unit][midi]") {
    checkVector(MidiEvent::pitchBend(ch(1), 0), {0xE0, 0x00, 0x00});
}
TEST_CASE("ENC-22 pitchBend ch 1, 16383", "[unit][midi]") {
    checkVector(MidiEvent::pitchBend(ch(1), 16383), {0xE0, 0x7F, 0x7F});
}
TEST_CASE("ENC-23 pitchBend ch 2, 1000", "[unit][midi]") {
    checkVector(MidiEvent::pitchBend(ch(2), 1000), {0xE1, 0x68, 0x07});
}

TEST_CASE("The encoder carries the release velocity of the event", "[unit][midi]") {
    checkVector(MidiEvent::noteOff(ch(1), 60, 0), {0x80, 0x3C, 0x00});
}

TEST_CASE("One codec never uses running status", "[unit][midi]") {
    const Midi1Codec codec;  // the same object encodes every event below
    const auto encode = [&codec](const MidiEvent::Made& made) {
        REQUIRE(made.ok());
        const auto r = codec.encode(made.value());
        REQUIRE(r.ok());
        return toVector(r.value());
    };
    CHECK(encode(MidiEvent::noteOn(ch(1), 60, 100)) == Bytes{0x90, 0x3C, 0x64});
    CHECK(encode(MidiEvent::noteOn(ch(1), 61, 100)) == Bytes{0x90, 0x3D, 0x64});
    CHECK(encode(MidiEvent::controlChange(ch(1), 7, 100)) == Bytes{0xB0, 0x07, 0x64});
    CHECK(encode(MidiEvent::noteOn(ch(1), 62, 100)) == Bytes{0x90, 0x3E, 0x64});
    CHECK(encode(MidiEvent::controlChange(ch(1), 7, 101)) == Bytes{0xB0, 0x07, 0x65});
}

TEST_CASE("EncodedBytes holds kEncodedBytesCapacity bytes", "[unit][midi]") {
    CHECK(kEncodedBytesCapacity == 514U);
    EncodedBytes e;
    CHECK(e.size() == 0U);
    for (std::size_t i = 0; i < kEncodedBytesCapacity; ++i) {
        e.push(static_cast<std::uint8_t>(i & 0x7F));
    }
    CHECK(e.size() == kEncodedBytesCapacity);
    CHECK(e.bytes().back() == static_cast<std::uint8_t>((kEncodedBytesCapacity - 1) & 0x7F));
}

TEST_CASE("each V1 kind reports unsupported", "[unit][midi]") {
    const std::vector<std::uint8_t> body{0x7D, 0x01};
    const std::vector<MidiEvent::Made> v1Events{
        MidiEvent::polyPressure(ch(1), 60, 50), MidiEvent::controlChange14(ch(1), 1, 8192),
        MidiEvent::nrpn(ch(1), 1029, 9000, 14), MidiEvent::rpn(ch(1), 0, 2, 7),
        MidiEvent::sysEx(body.data(), 2, 2),    MidiEvent::realtime(0xFA),
    };
    const Midi1Codec codec;
    for (const auto& made : v1Events) {
        REQUIRE(made.ok());
        const auto r = codec.encode(made.value());
        REQUIRE_FALSE(r.ok());
        CHECK(r.error().category == ErrorCategory::unsupported);
        CHECK(r.error().code == "midi.kind_unsupported");
        CHECK(r.error().path == "kind");
    }
}

TEST_CASE("Encoding makes zero allocations", "[unit][midi]") {
    const std::array<MidiEvent::Made, 6> events{
        MidiEvent::noteOn(ch(1), 60, 100),       MidiEvent::noteOff(ch(1), 60, 64),
        MidiEvent::controlChange(ch(1), 7, 100), MidiEvent::programChange(ch(1), 5),
        MidiEvent::channelPressure(ch(1), 64),   MidiEvent::pitchBend(ch(1), 8192)};
    const Midi1Codec codec;
    std::size_t encoded = 0;
    std::size_t sizeSum = 0;

    const AllocationScope scope;
    for (const auto& made : events) {
        const auto r = codec.encode(made.value());
        encoded += r.ok() ? 1U : 0U;
        sizeSum += r.ok() ? r.value().size() : 0U;
    }
    const std::size_t allocations = scope.allocations();
    const std::size_t deallocations = scope.deallocations();

    CHECK(encoded == 6U);
    CHECK(sizeSum == 3U + 3U + 3U + 2U + 2U + 3U);
    CHECK(allocations == 0U);
    CHECK(deallocations == 0U);
}
