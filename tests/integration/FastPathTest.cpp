// Fast-track integration (fast-plan §4): model -> mapping -> engine, then the same through
// AppFacade over the routing doubles, with the real control types.

#include "FakeEndpointDirectory.h"
#include "FakeKeepAwake.h"
#include "FakeVirtualEndpointHost.h"
#include "InMemoryProjectRepository.h"
#include "InMemoryRuntimeStateStore.h"
#include "InMemorySettingsStore.h"
#include "ManualClock.h"
#include "RecordingHaptics.h"
#include "RecordingMidiSender.h"
#include "RecordingMidiSink.h"
#include "ScriptedMidiReceiver.h"

#include "ms/application/AppFacade.h"
#include "ms/control_engine/Engine.h"
#include "ms/controls/BuiltinControls.h"
#include "ms/mapping/CompiledSurface.h"
#include "ms/storage/FileProjectRepository.h"
#include "ms/storage/ProjectCodec.h"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <memory>
#include <random>
#include <sstream>
#include <string>

using namespace ms;
using control_engine::PointerPhase;

namespace {

std::string example(const char* name) {
    const auto path = std::filesystem::path(__FILE__).parent_path().parent_path().parent_path() /
                      "docs" / "examples" / name;
    std::ifstream const in(path, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

struct Types {
    registry::ControlTypeRegistry types;
    control_engine::BehaviorRegistry behaviors;
    Types() { controls::registerBuiltinControls(types, behaviors); }
};

control_engine::PointerEvent drag(PointerPhase phase, float y, const foundation::Clock& clock) {
    control_engine::PointerEvent e;
    e.pointerId = 1;
    e.phase = phase;
    e.position = {44, y};
    e.controlSize = {88, 106};
    e.timestamp = clock.now();
    return e;
}

}  // namespace

TEST_CASE("fast path: a knob drag runs through model, mapping and engine as CC 74",
          "[integration]") {
    Types const t;
    auto loaded = storage::ProjectCodec::decode(example("minimal.midisurface"), t.types);
    REQUIRE(loaded.ok());
    const auto& project = loaded.value().project;
    auto compiled = mapping::compile(project, t.types, 1);
    REQUIRE(compiled.ok());

    foundation::ManualClock const clock;
    control_engine::RecordingMidiSink sink;
    control_engine::Engine engine{sink, t.behaviors, t.types, clock};
    engine.publish({std::make_shared<const model::Project>(project),
                    std::make_shared<const mapping::CompiledSurface>(compiled.value())});

    const model::ControlId knob{"cutoff"};
    engine.pointer(knob, drag(PointerPhase::down, 80, clock));
    engine.pointer(knob, drag(PointerPhase::move, 20, clock));
    engine.pointer(knob, drag(PointerPhase::up, 20, clock));
    REQUIRE_FALSE(sink.wire.empty());
    for (const auto& w : sink.wire) {
        CHECK(w.rfind("B0 4A ", 0) == 0);
    }
    CHECK(sink.wire.back() != "B0 4A 00");
    CHECK(engine.live(knob).positions[0] > 0.0);
}

TEST_CASE("fast path: the mixer example decodes with the real types and round trips on disk",
          "[integration]") {
    Types const t;
    auto decoded = storage::ProjectCodec::decode(example("mixer.midisurface"), t.types);
    INFO((decoded.ok()
              ? std::string{}
              : decoded.error().code + " " +
                    (decoded.error().issues.empty() ? decoded.error().message
                                                    : decoded.error().issues.front().path + " " +
                                                          decoded.error().issues.front().code)));
    REQUIRE(decoded.ok());
    const auto& project = decoded.value().project;
    REQUIRE(mapping::compile(project, t.types, 1).ok());

    // Unique per run: concurrent test processes share the temp directory.
    const auto dir = std::filesystem::temp_directory_path() /
                     ("ms-fast-path-test-" + std::to_string(std::random_device{}()));
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    storage::FileProjectRepository repo(dir, t.types);
    REQUIRE(repo.save(project).ok());
    auto reloaded = repo.load(project.id);
    REQUIRE(reloaded.ok());
    auto back = reloaded.value().project;
    back.meta.createdAt = project.meta.createdAt;  // save stamps both timestamps
    back.meta.modifiedAt = project.meta.modifiedAt;
    CHECK(back == project);
    std::filesystem::remove_all(dir);
}

namespace {

struct FacadeRig : Types {
    FacadeRig() {
        static_cast<void>(router.openVirtualPorts("MidiSurface"));
        settings.stored.seededProjects.reset();  // a fresh install
        app = std::make_unique<application::AppFacade>(
            application::AppFacade::Deps{repo, router, types, behaviors, clock, keepAwake, settings,
                                         runtimeState, network, haptics});
        const auto listed = app->listProjects();  // seeds "MIDI Mixer", "Live Set" and "Reason"
        REQUIRE(listed.ok());
        REQUIRE(listed.value().size() == 3);
        REQUIRE(app->openProject(listed.value().front().id, application::Mode::performance).ok());
    }
    void gesture(float from, float to) {
        control_engine::PointerEvent e = drag(PointerPhase::down, from, clock);
        e.controlSize = {120, 140};
        app->pointer(knob, e);
        e.phase = PointerPhase::move;
        e.position.y = to;
        app->pointer(knob, e);
        e.phase = PointerPhase::up;
        app->pointer(knob, e);
        app->frame();
    }

    const model::ControlId knob{"knob-1-a"};
    routing::FakeEndpointDirectory directory;
    routing::RecordingMidiSender sender;
    routing::ScriptedMidiReceiver receiver;
    routing::FakeVirtualEndpointHost host;
    routing::Router router{directory, sender, receiver, host};
    foundation::ManualClock clock;
    application::FakeKeepAwake keepAwake;
    application::RecordingHaptics haptics;
    application::InMemoryProjectRepository repo;
    storage::InMemorySettingsStore settings;
    storage::InMemoryRuntimeStateStore runtimeState;
    application::UnavailableNetworkMidiSession network;
    std::unique_ptr<application::AppFacade> app;
};

}  // namespace

TEST_CASE("fast path: a knob drag through AppFacade and Router sends B0 10 xx", "[integration]") {
    FacadeRig rig;
    rig.gesture(100, 20);
    REQUIRE_FALSE(rig.sender.sent.empty());
    for (const auto& s : rig.sender.sent) {
        REQUIRE(s.bytes.size() == 3);
        CHECK(s.bytes[0] == 0xB0);
        CHECK(s.bytes[1] == 0x10);
    }
    CHECK(rig.sender.sent.back().bytes[2] > 0);
    CHECK(rig.app->live(rig.knob).positions[0] > 0.0);
}

TEST_CASE("fast path: inbound B0 10 00 sets the knob and sends nothing", "[integration]") {
    FacadeRig rig;
    rig.gesture(100, 20);
    REQUIRE(rig.app->live(rig.knob).positions[0] > 0.0);
    rig.sender.sent.clear();
    const std::vector<std::uint8_t> bytes{0xB0, 0x10, 0x00};
    rig.host.deliver(bytes);
    rig.app->frame();
    CHECK(rig.app->live(rig.knob).positions[0] == 0.0);
    CHECK(rig.sender.sent.empty());
}

TEST_CASE("fast path: learn takes CC 20 from the input, then the knob sends CC 20",
          "[integration]") {
    FacadeRig rig;
    rig.app->enterEdit();
    REQUIRE(rig.app->armLearn(application::LearnTarget{rig.knob, 0}).ok());
    rig.host.deliver(std::vector<std::uint8_t>{0xB0, 0x14, 0x40});
    rig.app->frame();
    CHECK_FALSE(rig.app->learnTarget().has_value());
    rig.app->enterPerformance();
    rig.sender.sent.clear();
    rig.gesture(100, 20);
    REQUIRE_FALSE(rig.sender.sent.empty());
    CHECK(rig.sender.sent.back().bytes[1] == 0x14);
}

TEST_CASE("fast path: the monitor records the knob out and CC 16 in", "[integration]") {
    FacadeRig rig;
    rig.gesture(100, 20);
    REQUIRE_FALSE(rig.app->monitor().empty());
    CHECK(rig.app->monitor().back().outgoing);
    CHECK(rig.app->monitor().back().control == "1A");
    rig.host.deliver(std::vector<std::uint8_t>{0xB0, 0x10, 0x00});
    rig.app->frame();
    const auto& in = rig.app->monitor().back();
    CHECK_FALSE(in.outgoing);
    CHECK(in.event.index == 16);
    CHECK(in.control == "1A");
}

TEST_CASE("fast path: an exported project imports as a copy and exports the same pages",
          "[integration]") {
    FacadeRig rig;
    const auto id = rig.app->project().id;
    REQUIRE(rig.app->closeProject().ok());
    const auto bytes = rig.app->exportProject(id);
    REQUIRE(bytes.ok());
    const auto refused =
        rig.app->importProject(bytes.value(), application::ImportMode::refuseExisting);
    REQUIRE_FALSE(refused.ok());
    CHECK(refused.error().code == "app.import.exists");
    const auto copy = rig.app->importProject(bytes.value(), application::ImportMode::keepBoth);
    REQUIRE(copy.ok());
    CHECK(copy.value().id != id);
    const auto again = rig.app->exportProject(copy.value().id);
    REQUIRE(again.ok());
    const auto a = storage::ProjectCodec::decode(bytes.value(), rig.types);
    const auto b = storage::ProjectCodec::decode(again.value(), rig.types);
    REQUIRE(a.ok());
    REQUIRE(b.ok());
    CHECK(b.value().project.meta.name == "MIDI Mixer (imported)");
    CHECK(b.value().project.pages == a.value().project.pages);
}
