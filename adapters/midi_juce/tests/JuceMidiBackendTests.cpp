#include "ms/midi_juce/JuceMidiBackend.h"

#include <catch2/catch_test_macros.hpp>
#include <juce_events/juce_events.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <unistd.h>
#include <vector>

using namespace ms;
using namespace ms::midi_juce;

namespace {

class Collector final : public routing::RawMidiHandler {
public:
    void bytesReceived(std::span<const std::uint8_t> bytes,
                       foundation::TimePoint /*unused*/) noexcept override {
        const std::scoped_lock lock(mutex);
        received.insert(received.end(), bytes.begin(), bytes.end());
    }
    std::vector<std::uint8_t> snapshot() {
        const std::scoped_lock lock(mutex);
        return received;
    }
    std::mutex mutex;
    std::vector<std::uint8_t> received;
};

}  // namespace

TEST_CASE("midi_juce: lists endpoints", "[adapter][midi_juce]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    JuceMidiBackend const backend;
    for (const auto& e : backend.list()) {
        CHECK_FALSE(e.ref.identifier.empty());
        CHECK_FALSE(e.ownVirtual);  // none created yet
    }
}

// JUCE hides the app's own virtual endpoints from its device lists and refuses to open them, so
// an in-process loopback (send to the own destination, receive in its handler) is impossible;
// that part needs a second process (device test). Here: creation, listing and sending.
TEST_CASE("midi_juce: virtual ports are created and listed as own", "[adapter][midi_juce]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    JuceMidiBackend backend;
    Collector collector;
    const std::string name = "MidiSurface-test-" + std::to_string(::getpid());

    auto destination = backend.createDestination(name, collector);
    REQUIRE(destination.ok());
    auto source = backend.createSource(name);
    REQUIRE(source.ok());

    int own = 0;
    for (const auto& e : backend.list()) {
        if (e.ownVirtual && e.ref.name == name) {
            ++own;
        }
    }
    CHECK(own == 2);

    const std::vector<std::uint8_t> bytes{0xB0, 0x4A, 0x40};
    CHECK(backend.send(source.value(), bytes) == routing::SendStatus::ok);
    CHECK(backend.send(routing::OutputHandle{9999}, bytes) == routing::SendStatus::endpointGone);

    backend.close(destination.value());
    backend.close(source.value());
    CHECK(backend.send(source.value(), bytes) == routing::SendStatus::endpointGone);
}
