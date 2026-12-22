#include "FakeEndpointDirectory.h"
#include "FakeKeepAwake.h"
#include "FakeNetworkMidiSession.h"
#include "FakeVirtualEndpointHost.h"
#include "FixtureProject.h"
#include "InMemoryProjectRepository.h"
#include "InMemoryRuntimeStateStore.h"
#include "InMemorySettingsStore.h"
#include "ManualClock.h"
#include "RecordingHaptics.h"
#include "RecordingMidiSender.h"
#include "ScriptedMidiReceiver.h"

#include "ms/application/AppFacade.h"
#include "ms/controls/BuiltinControls.h"
#include "ms/editing/Commands.h"
#include "ms/storage/ProjectCodec.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <memory>

using namespace ms;
using namespace ms::application;
using namespace std::chrono_literals;

namespace {

struct Rig {
    Rig() {
        controls::registerBuiltinControls(types, behaviors);
        repo.projects.push_back(createFixtureProject());
        static_cast<void>(router.openVirtualPorts("MidiSurface"));
        app = std::make_unique<AppFacade>(AppFacade::Deps{repo, router, types, behaviors, clock,
                                                          keepAwake, settings, runtimeState,
                                                          network, haptics});
    }

    void open(Mode target) const {
        const auto listed = app->listProjects();
        REQUIRE(listed.ok());
        REQUIRE(app->openProject(listed.value().front().id, target).ok());
    }

    routing::FakeEndpointDirectory directory;
    routing::RecordingMidiSender sender;
    routing::ScriptedMidiReceiver receiver;
    routing::FakeVirtualEndpointHost host;
    routing::Router router{directory, sender, receiver, host};
    registry::ControlTypeRegistry types;
    control_engine::BehaviorRegistry behaviors;
    foundation::ManualClock clock;
    FakeKeepAwake keepAwake;
    RecordingHaptics haptics;
    InMemoryProjectRepository repo;
    storage::InMemorySettingsStore settings;
    storage::InMemoryRuntimeStateStore runtimeState;
    FakeNetworkMidiSession network;
    std::unique_ptr<AppFacade> app;
};

}  // namespace

TEST_CASE("application: the monitor records a knob drag out with the control name",
          "[unit][application][monitor]") {
    Rig rig;
    rig.open(Mode::performance);
    const model::ControlId knob{"knob-1"};
    using control_engine::PointerPhase;
    const auto ev = [&](PointerPhase phase, float y) {
        control_engine::PointerEvent e;
        e.pointerId = 1;
        e.phase = phase;
        e.position = {60, y};
        e.controlSize = {120, 140};
        e.timestamp = rig.clock.now();
        return e;
    };
    rig.app->pointer(knob, ev(PointerPhase::down, 70));
    rig.app->pointer(knob, ev(PointerPhase::move, 10));
    rig.app->pointer(knob, ev(PointerPhase::up, 10));
    rig.app->frame();
    REQUIRE_FALSE(rig.app->monitor().empty());
    const auto& e = rig.app->monitor().back();
    CHECK(e.outgoing);
    CHECK(e.event.kind == midi::MessageKind::controlChange);
    CHECK(e.event.index == 74);
    CHECK(e.control == "Cutoff");
    CHECK(e.endpoint == "All devices");  // the default of an unmapped project
    CHECK(rig.app->monitorCount() == rig.app->monitor().size());
}

TEST_CASE("application: the monitor records B0 4A 00 in, skips clock, clears, caps",
          "[unit][application][monitor]") {
    Rig rig;
    rig.open(Mode::performance);
    rig.host.deliver(std::vector<std::uint8_t>{0xF8});
    rig.host.deliver(std::vector<std::uint8_t>{0xB0, 0x4A, 0x00});
    rig.app->frame();
    REQUIRE(rig.app->monitor().size() == 1);
    const auto& e = rig.app->monitor().front();
    CHECK_FALSE(e.outgoing);
    CHECK(e.event.index == 74);
    CHECK(e.event.value == 0);
    CHECK(e.control == "Cutoff");

    rig.app->clearMonitor();
    CHECK(rig.app->monitor().empty());
    CHECK(rig.app->monitorCount() == 1);  // counts every entry ever recorded

    for (int i = 0; i < 2100; ++i) {
        rig.host.deliver(std::vector<std::uint8_t>{0xB0, 0x64, static_cast<std::uint8_t>(i % 128)});
        rig.app->frame();
    }
    CHECK(rig.app->monitor().size() == 2000);
    CHECK(rig.app->monitorCount() == 2101);
    CHECK(rig.app->monitor().front().control.empty());  // CC 100 is bound to no control
}
