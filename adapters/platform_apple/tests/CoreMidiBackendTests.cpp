#include "ms/platform_apple/CoreMidiBackend.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <type_traits>
#include <unistd.h>
#include <vector>

using namespace ms;
using ms::platform_apple::CoreMidiBackend;

namespace {

class Collector final : public routing::RawMidiHandler {
public:
    void bytesReceived(std::span<const std::uint8_t> bytes,
                       foundation::TimePoint /*unused*/) noexcept override {
        const std::scoped_lock lock(mutex_);
        received_.insert(received_.end(), bytes.begin(), bytes.end());
    }
    // Waits up to a second for `n` bytes.
    std::vector<std::uint8_t> await(std::size_t n) {
        for (int i = 0; i < 100; ++i) {
            {
                const std::scoped_lock lock(mutex_);
                if (received_.size() >= n) {
                    return received_;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        const std::scoped_lock lock(mutex_);
        return received_;
    }

private:
    std::mutex mutex_;
    std::vector<std::uint8_t> received_;
};

std::optional<routing::EndpointInfo> listed(const CoreMidiBackend& backend, const std::string& name,
                                            routing::Direction direction) {
    for (const auto& e : backend.list()) {
        if (e.ref.name == name && e.direction == direction) {
            return e;
        }
    }
    return std::nullopt;
}

}  // namespace

TEST_CASE("contract: CoreMidiBackend implements the four routing ports", "[unit][platform_apple]") {
    STATIC_REQUIRE(std::is_base_of_v<routing::EndpointDirectory, CoreMidiBackend>);
    STATIC_REQUIRE(std::is_base_of_v<routing::MidiSender, CoreMidiBackend>);
    STATIC_REQUIRE(std::is_base_of_v<routing::MidiReceiver, CoreMidiBackend>);
    STATIC_REQUIRE(std::is_base_of_v<routing::VirtualEndpointHost, CoreMidiBackend>);
    STATIC_REQUIRE(!std::is_abstract_v<CoreMidiBackend>);
}

// The own ports are listed exactly once each, flagged, with the direction the port contract gives
// them; then an in-process loopback through each proves send and receive.
TEST_CASE("platform_apple: virtual ports are listed as own and carry MIDI",
          "[adapter][platform_apple]") {
    CoreMidiBackend backend;
    const std::string name = "MidiSurface-test-" + std::to_string(::getpid());
    Collector atDestination;
    auto destination = backend.createDestination(name, atDestination);
    auto source = backend.createSource(name);
    if (!source.ok() || !destination.ok()) {
        SKIP("CoreMIDI refuses virtual endpoints in this process");
    }

    int own = 0;
    int foreign = 0;
    for (const auto& e : backend.list()) {
        CHECK_FALSE(e.ref.identifier.empty());
        if (e.ref.name == name) {
            ++(e.ownVirtual ? own : foreign);
        }
    }
    CHECK(own == 2);
    CHECK(foreign == 0);

    const auto ownSource = listed(backend, name, routing::Direction::output);
    const auto ownDestination = listed(backend, name, routing::Direction::input);
    REQUIRE(ownSource);
    REQUIRE(ownDestination);

    // Own source -> an input opened on it.
    Collector atInput;
    auto input = backend.open(ownSource->ref, atInput);
    REQUIRE(input.ok());
    const std::vector<std::uint8_t> cc{0xB0, 0x4A, 0x40};
    CHECK(backend.send(source.value(), cc) == routing::SendStatus::ok);
    CHECK(atInput.await(3) == cc);

    // An output opened on the own destination -> its handler.
    auto output = backend.open(routing::EndpointRef{ownDestination->ref});
    REQUIRE(output.ok());
    const std::vector<std::uint8_t> note{0x90, 0x3C, 0x64};
    CHECK(backend.send(output.value(), note) == routing::SendStatus::ok);
    CHECK(atDestination.await(3) == note);

    backend.close(input.value());
    backend.close(output.value());
    backend.close(source.value());
    backend.close(destination.value());
    CHECK(backend.send(source.value(), cc) == routing::SendStatus::endpointGone);
    CHECK_FALSE(listed(backend, name, routing::Direction::output));
}

TEST_CASE("platform_apple: opening an unknown endpoint fails", "[adapter][platform_apple]") {
    CoreMidiBackend backend;
    Collector c;
    CHECK_FALSE(backend.open(routing::EndpointRef{"not-a-number", "x"}).ok());
    CHECK_FALSE(backend.open(routing::EndpointRef{"12345", "x"}, c).ok());
}
