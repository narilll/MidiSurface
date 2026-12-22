#include "ms/midi_host/HostClock.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

using namespace ms::midi_host;

namespace {

std::vector<std::uint8_t> run(HostClock& clock, const HostTransport& t) {
    std::vector<std::uint8_t> out;
    clock.process(t, [&](std::uint8_t b) { out.push_back(b); });
    return out;
}

std::size_t count(const std::vector<std::uint8_t>& v, std::uint8_t b) {
    return static_cast<std::size_t>(std::count(v.begin(), v.end(), b));
}

}  // namespace

TEST_CASE("host clock: one beat is 24 clocks, FA once at the start", "[unit][midi_host]") {
    HostClock c;
    // 120 BPM, 0.5 s per beat; ten blocks of 0.05 s cover one beat.
    std::vector<std::uint8_t> all;
    for (int i = 0; i < 10; ++i) {
        const auto b = run(c, {true, i * 0.1, 120.0, 0.05});
        all.insert(all.end(), b.begin(), b.end());
    }
    REQUIRE(all.front() == HostClock::kStart);
    CHECK(count(all, HostClock::kStart) == 1);
    CHECK(count(all, HostClock::kClock) == 24);
}

TEST_CASE("host clock: nothing while stopped, FA again after a stop", "[unit][midi_host]") {
    HostClock c;
    CHECK(run(c, {false, 0.0, 120.0, 0.5}).empty());
    CHECK(run(c, {false, 1.0, 120.0, 0.5}).empty());
    CHECK(run(c, {true, 1.0, 120.0, 0.001}).front() == HostClock::kStart);
    CHECK(run(c, {true, 1.002, 120.0, 0.001}).empty());
    CHECK(run(c, {false, 1.004, 120.0, 0.001}).empty());
    CHECK(run(c, {true, 1.004, 120.0, 0.001}).front() == HostClock::kStart);
}

TEST_CASE("host clock: fractional ppq at block boundaries adds no drift", "[unit][midi_host]") {
    HostClock c;
    // 137.3 BPM and 256 frames @ 44.1 kHz never land on a tick boundary.
    const double block = 256.0 / 44100.0;
    const double bpm = 137.3;
    const double beatsPerBlock = bpm / 60.0 * block;
    std::size_t clocks = 0;
    const int blocks = 20000;
    for (int i = 0; i < blocks; ++i) {
        clocks += count(run(c, {true, i * beatsPerBlock, bpm, block}), HostClock::kClock);
    }
    CHECK(clocks == static_cast<std::size_t>(blocks * beatsPerBlock * 24.0));
}

TEST_CASE("host clock: a backwards jump while playing sends FA and no clock burst",
          "[unit][midi_host]") {
    HostClock c;
    (void)run(c, {true, 8.0, 120.0, 0.01});
    const auto loop = run(c, {true, 0.0, 120.0, 0.01});  // loop back to the start
    REQUIRE_FALSE(loop.empty());
    CHECK(loop.front() == HostClock::kStart);
    CHECK(count(loop, HostClock::kClock) <= 1);
    CHECK(count(run(c, {true, 0.01, 120.0, 0.01}), HostClock::kStart) == 0);
}

TEST_CASE("host clock: a degenerate block emits no clock", "[unit][midi_host]") {
    HostClock c;
    CHECK(count(run(c, {true, 1.0, 0.0, 0.01}), HostClock::kClock) == 0);
    CHECK(count(run(c, {true, 1.0, 120.0, 0.0}), HostClock::kClock) == 0);
}
