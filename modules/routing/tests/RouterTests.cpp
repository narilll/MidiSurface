#include "FakeEndpointDirectory.h"
#include "FakeVirtualEndpointHost.h"
#include "RecordingMidiSender.h"
#include "ScriptedMidiReceiver.h"

#include "ms/routing/Router.h"

#include <catch2/catch_test_macros.hpp>

#include <vector>

using namespace ms;
using namespace ms::routing;

namespace {

struct Rig {
    FakeEndpointDirectory directory;
    RecordingMidiSender sender;
    ScriptedMidiReceiver receiver;
    FakeVirtualEndpointHost host;
    Router router{directory, sender, receiver, host};
    int changes = 0;
    foundation::Connection connection = router.changed.connect([this] { ++changes; });
};

const EndpointInfo kKeys{{"in-1", "Keys"}, Direction::input, false};
const EndpointInfo kSynth{{"out-1", "Synth"}, Direction::output, false};

std::vector<midi::MidiEvent> drain(Router& r) {
    std::vector<midi::MidiEvent> out;
    r.drainInbound([&](const midi::MidiEvent& e) { out.push_back(e); });
    return out;
}

}  // namespace

TEST_CASE("routing: endpoints list the own virtual ones, flagged", "[unit][routing]") {
    Rig r;
    r.directory.add(kKeys);
    r.directory.add({{"v-1", "MidiSurface"}, Direction::input, true});
    const auto list = r.router.endpoints();
    REQUIRE(list.size() == 2);
    CHECK_FALSE(list[0].ownVirtual);
    CHECK(list[1].ownVirtual);
}

// UX-CONN-02, MIDI_SPEC.md §12.2: "MidiSurface (this app)" is a valid choice that opens nothing.
TEST_CASE("routing: selecting the own virtual ports connects without opening them",
          "[unit][routing]") {
    Rig r;
    REQUIRE(r.router.openVirtualPorts("MidiSurface").ok());
    const EndpointInfo ownIn{{"v-d", "MidiSurface"}, Direction::input, true};
    const EndpointInfo ownOut{{"v-s", "MidiSurface"}, Direction::output, true};
    r.directory.add(ownIn);
    r.directory.add(ownOut);
    const auto epoch = r.router.connectionEpoch();

    REQUIRE(r.router.selectInput(ownIn.ref).ok());
    REQUIRE(r.router.selectOutput(ownOut.ref).ok());
    CHECK(r.router.inputStatus() == PortStatus::connected);
    CHECK(r.router.outputStatus() == PortStatus::connected);
    CHECK(r.receiver.opened.empty());
    CHECK(r.sender.opened.empty());
    CHECK(r.router.connectionEpoch() == epoch + 1);

    // Sent once, to the virtual source only.
    r.router.send(midi::MidiEvent::controlChange(midi::Channel{1}, 0x4A, 0x40).value());
    REQUIRE(r.sender.sent.size() == 1);
    CHECK(r.sender.sent[0].handle == r.host.source);

    // After a restart the own ports may carry new identifiers: found again by name.
    r.directory.remove("v-d");
    CHECK(r.router.inputStatus() == PortStatus::missing);
    r.directory.add({{"v-d2", "MidiSurface"}, Direction::input, true});
    CHECK(r.router.inputStatus() == PortStatus::connected);
    CHECK(r.router.selectedInput()->identifier == "v-d2");
}

TEST_CASE("routing: selecting an output opens it and send reaches it", "[unit][routing]") {
    Rig r;
    r.directory.add(kSynth);
    CHECK_FALSE(r.router.virtualPortsOpen());
    REQUIRE(r.router.openVirtualPorts("MidiSurface").ok());
    CHECK(r.router.virtualPortsOpen());
    CHECK(r.host.sourceName == "MidiSurface");
    CHECK(r.host.destinationName == "MidiSurface");
    REQUIRE(r.router.selectOutput(kSynth.ref).ok());
    CHECK(r.router.outputStatus() == PortStatus::connected);
    REQUIRE(r.sender.opened.size() == 1);

    const auto cc = midi::MidiEvent::controlChange(midi::Channel{1}, 0x4A, 0x40).value();
    r.router.send(cc);
    REQUIRE(r.sender.sent.size() == 2);
    const std::vector<std::uint8_t> expected{0xB0, 0x4A, 0x40};
    CHECK(r.sender.sent[0].bytes == expected);
    CHECK(r.sender.sent[0].handle == OutputHandle{1});
    CHECK(r.sender.sent[1].handle == r.host.source);
    CHECK(r.sender.sent[1].bytes == expected);
}

TEST_CASE("routing: send without any output sends nothing", "[unit][routing]") {
    Rig r;
    r.router.send(midi::MidiEvent::noteOn(midi::Channel{1}, 60, 100).value());
    CHECK(r.sender.sent.empty());
}

TEST_CASE("routing: reselecting the output closes the old one; none unmaps", "[unit][routing]") {
    Rig r;
    r.directory.add(kSynth);
    r.directory.add({{"out-2", "Other"}, Direction::output, false});
    REQUIRE(r.router.selectOutput(kSynth.ref).ok());
    REQUIRE(r.router.selectOutput(EndpointRef{"out-2", "Other"}).ok());
    CHECK(r.sender.closed == std::vector<OutputHandle>{OutputHandle{1}});
    CHECK(r.router.outputStatus() == PortStatus::connected);
    REQUIRE(r.router.selectOutput(std::nullopt).ok());
    CHECK(r.router.outputStatus() == PortStatus::unmapped);
    CHECK(r.sender.closed.size() == 2);
    CHECK_FALSE(r.router.selectedOutput().has_value());
}

TEST_CASE("routing: inbound bytes split across calls arrive in order", "[unit][routing]") {
    Rig r;
    r.directory.add(kKeys);
    REQUIRE(r.router.selectInput(kKeys.ref).ok());
    CHECK(r.router.inputStatus() == PortStatus::connected);
    const InputHandle h{1};
    const std::vector<std::uint8_t> a{0xB0, 0x4A};
    const std::vector<std::uint8_t> b{0x10, 0x90, 60, 100, 0xF8, 0xF0, 1, 2, 0xF7, 0x80, 60};
    const std::vector<std::uint8_t> c{0};
    r.receiver.deliver(h, a);
    CHECK(drain(r.router).empty());
    r.receiver.deliver(h, b);
    r.receiver.deliver(h, c);
    const auto events = drain(r.router);  // SysEx dropped, clock kept
    REQUIRE(events.size() == 4);
    CHECK(events[0].kind == midi::MessageKind::controlChange);
    CHECK(events[0].index == 0x4A);
    CHECK(events[0].value == 0x10);
    CHECK(events[1].kind == midi::MessageKind::noteOn);
    CHECK(events[2].kind == midi::MessageKind::realtime);
    CHECK(events[3].kind == midi::MessageKind::noteOff);
    CHECK(drain(r.router).empty());
}

TEST_CASE("routing: the virtual destination is drained too", "[unit][routing]") {
    Rig r;
    REQUIRE(r.router.openVirtualPorts("MidiSurface").ok());
    const std::vector<std::uint8_t> bytes{0xB0, 0x4A, 0x00};
    r.host.deliver(bytes);
    const auto events = drain(r.router);
    REQUIRE(events.size() == 1);
    CHECK(events[0].index == 0x4A);
}

TEST_CASE("routing: failing virtual ports report the error", "[unit][routing]") {
    Rig r;
    r.host.fail = true;
    CHECK_FALSE(r.router.openVirtualPorts("x").ok());
    CHECK_FALSE(r.router.virtualPortsOpen());
}

TEST_CASE("routing: removal makes the selection missing, reappearance reconnects",
          "[unit][routing]") {
    Rig r;
    r.directory.add(kKeys);
    REQUIRE(r.router.selectInput(kKeys.ref).ok());
    r.directory.remove("in-1");
    CHECK(r.router.inputStatus() == PortStatus::missing);
    CHECK(r.router.selectedInput().has_value());
    CHECK(r.receiver.closed.size() == 1);

    r.directory.add(kKeys);  // same identifier
    CHECK(r.router.inputStatus() == PortStatus::connected);
    CHECK(r.receiver.opened.size() == 2);

    r.directory.remove("in-1");
    r.directory.add({{"in-9", "Keys"}, Direction::input, false});  // new identifier, same name
    CHECK(r.router.inputStatus() == PortStatus::connected);
    CHECK(r.router.selectedInput()->identifier == "in-9");
    CHECK(r.receiver.opened.size() == 3);
}

TEST_CASE("routing: selecting an absent endpoint is missing; output likewise", "[unit][routing]") {
    Rig r;
    REQUIRE(r.router.selectOutput(EndpointRef{"gone", "Gone"}).ok());
    CHECK(r.router.outputStatus() == PortStatus::missing);
    CHECK(r.sender.opened.empty());
    r.directory.add({{"gone", "Gone"}, Direction::output, false});
    CHECK(r.router.outputStatus() == PortStatus::connected);
    CHECK(r.changes >= 2);
}

TEST_CASE("routing: an endpoint of the other direction does not match", "[unit][routing]") {
    Rig r;
    r.directory.add(kSynth);
    REQUIRE(r.router.selectInput(kSynth.ref).ok());
    CHECK(r.router.inputStatus() == PortStatus::missing);
}

TEST_CASE("routing: a failing open is missing", "[unit][routing]") {
    Rig r;
    r.directory.add(kKeys);
    r.receiver.failOpen = true;
    REQUIRE(r.router.selectInput(kKeys.ref).ok());
    CHECK(r.router.inputStatus() == PortStatus::missing);
}

TEST_CASE("routing: destruction closes everything and detaches the listener", "[unit][routing]") {
    FakeEndpointDirectory directory;
    RecordingMidiSender sender;
    ScriptedMidiReceiver receiver;
    FakeVirtualEndpointHost host;
    directory.add(kKeys);
    {
        Router router{directory, sender, receiver, host};
        REQUIRE(router.openVirtualPorts("x").ok());
        REQUIRE(router.selectInput(kKeys.ref).ok());
        CHECK(directory.listener() == &router);
    }
    CHECK(directory.listener() == nullptr);
    CHECK(receiver.closed.size() == 2);  // the input and the virtual destination
    CHECK(sender.closed.size() == 1);    // the virtual source
}

TEST_CASE("routing: the connection epoch counts output selections and reconnects, not removals",
          "[unit][routing]") {
    Rig r;
    r.directory.add(kKeys);
    r.directory.add(kSynth);
    r.directory.add({{"out-2", "Other"}, Direction::output, false});
    CHECK(r.router.connectionEpoch() == 0);
    REQUIRE(r.router.selectOutput(kSynth.ref).ok());
    CHECK(r.router.connectionEpoch() == 1);
    REQUIRE(r.router.selectInput(kKeys.ref).ok());  // an input is not counted
    CHECK(r.router.connectionEpoch() == 1);
    REQUIRE(r.router.selectOutput(kSynth.ref).ok());  // already connected: nothing changes
    CHECK(r.router.connectionEpoch() == 1);
    REQUIRE(r.router.selectOutput(EndpointRef{"out-2", "Other"}).ok());  // reselect
    CHECK(r.router.connectionEpoch() == 2);

    r.directory.remove("out-2");
    CHECK(r.router.outputStatus() == PortStatus::missing);
    CHECK(r.router.connectionEpoch() == 2);
    r.directory.add({{"out-7", "Other"}, Direction::output, false});  // reconnect by name
    CHECK(r.router.outputStatus() == PortStatus::connected);
    CHECK(r.router.connectionEpoch() == 3);
    CHECK(r.router.selectedOutput() == EndpointRef{"out-7", "Other"});

    REQUIRE(r.router.selectOutput(std::nullopt).ok());
    CHECK(r.router.connectionEpoch() == 3);
    r.receiver.failOpen = true;
    r.directory.remove("in-1");
    r.directory.add(kKeys);  // listed again, but the open fails
    CHECK(r.router.connectionEpoch() == 3);
}

TEST_CASE("routing: RT-01..RT-04 reconnection by identifier, else by one name", "[unit][routing]") {
    const EndpointRef stored{"123", "USB MIDI"};
    SECTION("RT-01 identifier match: open it, name not updated") {
        Rig r;
        r.directory.add({{"123", "USB MIDI 2"}, Direction::output, false});
        REQUIRE(r.router.selectOutput(stored).ok());
        CHECK(r.router.outputStatus() == PortStatus::connected);
        CHECK(r.router.selectedOutput() == stored);
        CHECK(r.sender.opened.at(0).identifier == "123");
    }
    SECTION("RT-02 one name match: open it, identifier updated") {
        Rig r;
        r.directory.add({{"456", "USB MIDI"}, Direction::output, false});
        REQUIRE(r.router.selectOutput(stored).ok());
        CHECK(r.router.outputStatus() == PortStatus::connected);
        CHECK(r.router.selectedOutput() == EndpointRef{"456", "USB MIDI"});
    }
    SECTION("RT-03 two name matches: missing") {
        Rig r;
        r.directory.add({{"456", "USB MIDI"}, Direction::output, false});
        r.directory.add({{"789", "USB MIDI"}, Direction::output, false});
        REQUIRE(r.router.selectOutput(stored).ok());
        CHECK(r.router.outputStatus() == PortStatus::missing);
        CHECK(r.router.selectedOutput() == stored);
        CHECK(r.router.connectionEpoch() == 0);
    }
    SECTION("RT-04 no match: missing") {
        Rig r;
        r.directory.add({{"456", "Other"}, Direction::output, false});
        REQUIRE(r.router.selectOutput(stored).ok());
        CHECK(r.router.outputStatus() == PortStatus::missing);
    }
}

// MIDI_SPEC.md §12.6: "All devices" fans out over every foreign endpoint, follows hot-plug.
TEST_CASE("routing: All devices sends to every foreign output and follows hot-plug",
          "[unit][routing]") {
    Rig r;
    REQUIRE(r.router.openVirtualPorts("MidiSurface").ok());
    r.directory.add(kSynth);
    r.directory.add({{"v-s", "MidiSurface"}, Direction::output, true});
    CHECK(r.router.sentCount() == 0);
    REQUIRE(r.router.selectOutput(allDevices()).ok());
    CHECK(r.router.outputStatus() == PortStatus::connected);
    CHECK(r.sender.opened == std::vector<EndpointRef>{kSynth.ref});  // never the own source
    const auto epoch = r.router.connectionEpoch();

    r.directory.add({{"out-2", "Drums"}, Direction::output, false});
    CHECK(r.sender.opened.size() == 2);
    CHECK(r.router.connectionEpoch() == epoch + 1);  // the new device gets fresh sent state

    r.router.send(midi::MidiEvent::controlChange(midi::Channel{1}, 7, 1).value());
    REQUIRE(r.sender.sent.size() == 3);  // Synth, Drums, the own source: once each
    CHECK(r.sender.sent[0].handle == OutputHandle{1});
    CHECK(r.sender.sent[1].handle == OutputHandle{2});
    CHECK(r.sender.sent[2].handle == r.host.source);
    CHECK(r.router.sentCount() == 1);

    r.directory.remove("out-1");
    CHECK(r.sender.closed == std::vector<OutputHandle>{OutputHandle{1}});
    CHECK(r.router.outputStatus() == PortStatus::connected);
    r.directory.remove("out-2");
    CHECK(r.router.outputStatus() == PortStatus::missing);
    CHECK(r.router.selectedOutput() == allDevices());

    r.directory.add(kSynth);
    REQUIRE(r.router.selectOutput(std::nullopt).ok());
    CHECK(r.sender.closed.size() == 3);
    CHECK(r.router.outputStatus() == PortStatus::unmapped);
}

TEST_CASE("routing: All devices merges every foreign input", "[unit][routing]") {
    Rig r;
    REQUIRE(r.router.openVirtualPorts("MidiSurface").ok());
    r.directory.add(kKeys);
    r.directory.add({{"in-2", "Pads"}, Direction::input, false});
    r.directory.add({{"v-d", "MidiSurface"}, Direction::input, true});
    REQUIRE(r.router.selectInput(allDevices()).ok());
    CHECK(r.router.inputStatus() == PortStatus::connected);
    REQUIRE(r.receiver.opened.size() == 2);

    const std::vector<std::uint8_t> a{0xB0, 1, 2};
    const std::vector<std::uint8_t> b{0x90, 60, 100};
    r.receiver.deliver(InputHandle{1}, a);
    r.receiver.deliver(InputHandle{2}, b);
    r.host.deliver(a);  // the own destination is drained as always, but is not "received"
    CHECK(drain(r.router).size() == 3);
    CHECK(r.router.receivedCount() == 2);

    REQUIRE(r.router.selectInput(kKeys.ref).ok());  // back to one: the others close
    CHECK(r.receiver.closed.size() == 2);
    CHECK(r.receiver.opened.size() == 3);
}

TEST_CASE("routing: clock and transport are delivered, FE/FF/SysEx dropped, none count as received",
          "[unit][routing]") {
    Rig r;
    r.directory.add(kKeys);
    REQUIRE(r.router.selectInput(kKeys.ref).ok());
    const std::vector<std::uint8_t> bytes{0xF8, 0xFA, 0xFB, 0xFC, 0xFE, 0xFF, 0xF0,
                                          0x7D, 0x01, 0xF7, 0x90, 60,   100};
    r.receiver.deliver(InputHandle{1}, bytes);
    const auto got = drain(r.router);
    REQUIRE(got.size() == 5);
    CHECK(got[0].index == 0xF8);
    CHECK(got[1].index == 0xFA);
    CHECK(got[2].index == 0xFB);
    CHECK(got[3].index == 0xFC);
    CHECK(got[4].kind == midi::MessageKind::noteOn);
    CHECK(r.router.receivedCount() == 1);
}
