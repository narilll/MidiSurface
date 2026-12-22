#pragma once

// The facade over every test double (application tests).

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

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ms::application {

struct Rig {
    Rig() {
        controls::registerBuiltinControls(types, behaviors);
        repo.projects.push_back(createFixtureProject());
        static_cast<void>(router.openVirtualPorts("MidiSurface"));
        restart();
    }

    // A new facade over the same stores and devices, as after an app relaunch.
    void restart() {
        app.reset();
        app = std::make_unique<AppFacade>(AppFacade::Deps{repo, router, types, behaviors, clock,
                                                          keepAwake, settings, runtimeState,
                                                          network, haptics});
    }

    // Seeds the library and opens the demo.
    void openDemo(Mode target) const {
        const auto listed = app->listProjects();
        REQUIRE(listed.ok());
        REQUIRE(listed.value().size() == 1);
        const auto opened = app->openProject(listed.value().front().id, target);
        INFO((opened.ok() ? std::string{} : opened.error().code));
        REQUIRE(opened.ok());
    }

    control_engine::PointerEvent event(control_engine::PointerPhase phase, float x, float y) const {
        control_engine::PointerEvent e;
        e.pointerId = 1;
        e.phase = phase;
        e.position = {x, y};
        e.controlSize = {120, 140};
        e.timestamp = clock.now();
        return e;
    }

    // A client sends to the app's virtual destination.
    void deliver(std::vector<std::uint8_t> bytes) { host.deliver(bytes); }
    [[nodiscard]] std::vector<std::uint8_t> lastSent() const {
        REQUIRE_FALSE(sender.sent.empty());
        return sender.sent.back().bytes;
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

}  // namespace ms::application
