#include "ManualClock.h"
#include "StressConfig.h"

#include "ms/midi/MidiEvent.h"
#include "ms/midi_host/HostMidiBackend.h"
#include "ms/routing/Router.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <thread>
#include <vector>

using namespace ms;
using namespace ms::midi_host;
using namespace std::chrono_literals;
using routing::SendStatus;

namespace {

using Bytes = std::vector<std::uint8_t>;

class Collector final : public routing::RawMidiHandler {
public:
    void bytesReceived(std::span<const std::uint8_t> bytes,
                       foundation::TimePoint) noexcept override {
        received.insert(received.end(), bytes.begin(), bytes.end());
    }
    Bytes received;
};

struct Rig {
    foundation::ManualClock clock;
    HostMidiBackend backend{clock};
    Collector in;
    routing::OutputHandle out = backend.createSource("MidiSurface").value();

    std::vector<Bytes> pull(std::size_t max = 1000) {
        std::vector<Bytes> got;
        backend.pullOutgoing(
            [&](std::span<const std::uint8_t> b) { got.emplace_back(b.begin(), b.end()); }, max);
        return got;
    }
};

}  // namespace

TEST_CASE("midi_host: send reaches pullOutgoing in order", "[unit][midi_host]") {
    Rig r;
    CHECK(r.backend.send(r.out, Bytes{0x90, 60, 100}) == SendStatus::ok);
    CHECK(r.backend.send(r.out, Bytes{0xB0, 7, 64}) == SendStatus::ok);
    CHECK(r.backend.send(r.out, Bytes{0xF8}) == SendStatus::ok);
    const auto got = r.pull();
    REQUIRE(got.size() == 3);
    CHECK(got[0] == Bytes{0x90, 60, 100});
    CHECK(got[1] == Bytes{0xB0, 7, 64});
    CHECK(got[2] == Bytes{0xF8});
    CHECK(r.pull().empty());
}

TEST_CASE("midi_host: pullOutgoing honours max and leaves the rest", "[unit][midi_host]") {
    Rig r;
    for (std::uint8_t i = 0; i < 5; ++i) {
        REQUIRE(r.backend.send(r.out, Bytes{0x90, i, 1}) == SendStatus::ok);
    }
    CHECK(r.pull(2).size() == 2);
    const auto rest = r.pull(10);
    REQUIRE(rest.size() == 3);
    CHECK(rest[0][1] == 2);
}

TEST_CASE("midi_host: a full queue fails, then recovers after a pull", "[unit][midi_host]") {
    Rig r;
    for (std::size_t i = 0; i < HostMidiBackend::kQueueCapacity; ++i) {
        REQUIRE(r.backend.send(r.out, Bytes{0xF8}) == SendStatus::ok);
    }
    CHECK(r.backend.send(r.out, Bytes{0xF8}) == SendStatus::failed);
    CHECK(r.pull(1).size() == 1);
    CHECK(r.backend.send(r.out, Bytes{0xF8}) == SendStatus::ok);
}

TEST_CASE("midi_host: more than 16 bytes fails, 16 fits", "[unit][midi_host]") {
    Rig r;
    CHECK(r.backend.send(r.out, Bytes(17, 0x01)) == SendStatus::failed);
    CHECK(r.backend.send(r.out, Bytes(16, 0x01)) == SendStatus::ok);
    CHECK(r.pull().size() == 1);
}

TEST_CASE("midi_host: send fails when the host has not pulled for 100 ms", "[unit][midi_host]") {
    Rig r;
    r.clock.advance(100ms);
    CHECK(r.backend.send(r.out, Bytes{0xF8}) == SendStatus::ok);
    r.clock.advance(1ms);
    CHECK(r.backend.send(r.out, Bytes{0xF8}) == SendStatus::failed);
    (void)r.pull();  // the render side is back
    CHECK(r.backend.send(r.out, Bytes{0xF8}) == SendStatus::ok);
}

TEST_CASE("midi_host: unknown, unopened or closed source handles fail", "[unit][midi_host]") {
    foundation::ManualClock clock;
    HostMidiBackend backend{clock};
    CHECK(backend.send({1}, Bytes{0xF8}) == SendStatus::failed);
    const auto out = backend.createSource("x").value();
    CHECK(backend.send({out.id + 1}, Bytes{0xF8}) == SendStatus::failed);
    CHECK(backend.send(out, Bytes{0xF8}) == SendStatus::ok);
    backend.close(out);
    CHECK(backend.send(out, Bytes{0xF8}) == SendStatus::failed);
}

TEST_CASE("midi_host: a stale backlog drops note-ons and keeps everything else",
          "[unit][midi_host]") {
    Rig r;
    REQUIRE(r.backend.send(r.out, Bytes{0x90, 60, 100}) == SendStatus::ok);
    REQUIRE(r.backend.send(r.out, Bytes{0xB0, 7, 64}) == SendStatus::ok);
    REQUIRE(r.backend.send(r.out, Bytes{0x91, 61, 0}) == SendStatus::ok);  // note-on vel 0 = off
    REQUIRE(r.backend.send(r.out, Bytes{0x80, 60, 0}) == SendStatus::ok);
    r.clock.advance(200ms);
    const auto got = r.pull();
    REQUIRE(got.size() == 3);
    CHECK(got[0] == Bytes{0xB0, 7, 64});
    CHECK(got[1] == Bytes{0x91, 61, 0});
    CHECK(got[2] == Bytes{0x80, 60, 0});
    // a fresh pull is not stale: note-ons pass
    REQUIRE(r.backend.send(r.out, Bytes{0x90, 62, 100}) == SendStatus::ok);
    CHECK(r.pull().size() == 1);
}

TEST_CASE("midi_host: no system endpoints, nothing to open", "[unit][midi_host]") {
    Rig r;
    CHECK(r.backend.list().empty());
    CHECK_FALSE(r.backend.open(routing::EndpointRef{"a", "b"}).ok());
    CHECK_FALSE(r.backend.open(routing::EndpointRef{"a", "b"}, r.in).ok());
}

TEST_CASE("midi_host: pushIncoming reaches the destination handler until close",
          "[unit][midi_host]") {
    Rig r;
    const auto in = r.backend.createDestination("MidiSurface", r.in).value();
    CHECK_FALSE(r.backend.createDestination("again", r.in).ok());
    const Bytes b{0xB0, 1, 2};
    r.backend.pushIncoming(b, foundation::TimePoint{5});
    CHECK(r.in.received == b);
    r.backend.close(in);
    r.backend.pushIncoming(b, foundation::TimePoint{6});
    CHECK(r.in.received == b);
}

TEST_CASE("midi_host: close waits for a running callback", "[unit][midi_host]") {
    struct Blocking final : routing::RawMidiHandler {
        void bytesReceived(std::span<const std::uint8_t>, foundation::TimePoint) noexcept override {
            inside = true;
            while (!release) {
                std::this_thread::yield();
            }
        }
        std::atomic<bool> inside{false};
        std::atomic<bool> release{false};
    } handler;
    Rig r;
    const auto in = r.backend.createDestination("MidiSurface", handler).value();
    std::thread render([&] { r.backend.pushIncoming(Bytes{0xF8}, foundation::TimePoint{}); });
    while (!handler.inside) {
        std::this_thread::yield();
    }
    std::atomic<bool> closed{false};
    std::thread closer([&] {
        r.backend.close(in);
        closed = true;
    });
    std::this_thread::sleep_for(50ms);
    CHECK_FALSE(closed);
    handler.release = true;
    closer.join();
    render.join();
    CHECK(closed);
}

TEST_CASE("midi_host: Router over the backend sends to pullOutgoing", "[unit][midi_host]") {
    Rig r;
    routing::Router router{r.backend, r.backend, r.backend, r.backend};
    REQUIRE(router.openVirtualPorts("MidiSurface").ok());
    r.backend.pullOutgoing([](std::span<const std::uint8_t>) {}, 1);
    router.send(midi::MidiEvent::controlChange(midi::Channel{1}, 7, 100).value());
    const auto got = r.pull();
    REQUIRE(got.size() == 1);
    CHECK(got[0] == Bytes{0xB0, 7, 100});
}

TEST_CASE("midi_host: Router over the backend drains pushIncoming", "[unit][midi_host]") {
    Rig r;
    routing::Router router{r.backend, r.backend, r.backend, r.backend};
    REQUIRE(router.openVirtualPorts("MidiSurface").ok());
    r.backend.pushIncoming(Bytes{0xB0, 7, 100}, foundation::TimePoint{1});
    std::vector<midi::MidiEvent> events;
    router.drainInbound([&](const midi::MidiEvent& e) { events.push_back(e); });
    REQUIRE(events.size() == 1);
    CHECK(events[0].kind == midi::MessageKind::controlChange);
    CHECK(events[0].index == 7);
    CHECK(events[0].value == 100);
    CHECK(r.pull().empty());  // no thru: input never comes back out
}

TEST_CASE("midi_host: two threads move 1e6 packets without loss or reorder",
          "[stress][midi_host]") {
    foundation::ManualClock clock;
    HostMidiBackend backend{clock};
    const auto out = backend.createSource("MidiSurface").value();
    const std::uint64_t total = foundation::stressIterations(1'000'000);
    std::atomic<std::uint64_t> consumed{0};
    std::atomic<bool> inOrder{true};
    std::atomic<bool> abort{false};
    // A lost packet must fail the test, not hang it.
    const auto deadline = std::chrono::steady_clock::now() + 60s;

    std::thread render([&] {
        std::uint64_t next = 0;
        while (next < total && !abort) {
            backend.pullOutgoing(
                [&](std::span<const std::uint8_t> b) {
                    std::uint32_t seq = 0;
                    if (b.size() != 4) {
                        inOrder = false;
                    } else {
                        seq = std::uint32_t{b[0]} | std::uint32_t{b[1]} << 8 |
                              std::uint32_t{b[2]} << 16 | std::uint32_t{b[3]} << 24;
                    }
                    inOrder = inOrder && seq == static_cast<std::uint32_t>(next);
                    ++next;
                    consumed.store(next, std::memory_order_release);
                },
                64);
            if (std::chrono::steady_clock::now() > deadline) {
                abort = true;
            }
        }
    });

    bool sentAll = true;
    for (std::uint64_t i = 0; i < total && !abort; ++i) {
        // Stay below capacity: the test is about loss in the queue, not about overload.
        while (i - consumed.load(std::memory_order_acquire) >= HostMidiBackend::kQueueCapacity &&
               !abort) {
            std::this_thread::yield();
        }
        const auto s = static_cast<std::uint32_t>(i);
        const std::uint8_t b[4] = {static_cast<std::uint8_t>(s), static_cast<std::uint8_t>(s >> 8),
                                   static_cast<std::uint8_t>(s >> 16),
                                   static_cast<std::uint8_t>(s >> 24)};
        if (backend.send(out, b) != SendStatus::ok) {
            sentAll = false;
            abort = true;
        }
    }
    render.join();
    CHECK(sentAll);
    CHECK(consumed == total);
    CHECK(inOrder);
}
