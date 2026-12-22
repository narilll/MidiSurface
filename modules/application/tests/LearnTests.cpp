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
#include "ms/model/Operations.h"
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
const model::ControlId kKnob{"knob-1"};
const model::ControlId kButton{"button-2"};

const model::Control& control(const Rig& rig, const model::ControlId& id) {
    const auto path = model::findControl(rig.app->project(), id);
    REQUIRE(path.has_value());
    return *model::controlAt(rig.app->project(), *path);
}

void feed(Rig& rig, std::vector<std::uint8_t> bytes) { rig.host.deliver(bytes); }

}  // namespace

TEST_CASE("learn: LRN-01 a CC replaces the binding's message in one undo step",
          "[unit][application][learn]") {
    Rig rig;
    rig.open(Mode::edit);
    REQUIRE(rig.app->armLearn(LearnTarget{kKnob, 0}).ok());
    CHECK(rig.app->learnTarget() == LearnTarget{kKnob, 0});
    feed(rig, {0xB0, 0x4A, 0x40});
    rig.app->frame();
    CHECK_FALSE(rig.app->learnTarget().has_value());
    const auto& cc = std::get<model::CcSpec>(control(rig, kKnob).bindings[0].message);
    CHECK(cc.controller == 74);
    CHECK(cc.channel == 1);

    REQUIRE(rig.app->armLearn(LearnTarget{kKnob, 0}).ok());
    feed(rig, {0xB0, 0x0A, 0x40});
    rig.app->frame();
    CHECK(std::get<model::CcSpec>(control(rig, kKnob).bindings[0].message).controller == 10);
    rig.app->undo();
    CHECK(std::get<model::CcSpec>(control(rig, kKnob).bindings[0].message).controller == 74);
}

TEST_CASE("learn: FB-10 an event while armed goes to learn only, no value changes",
          "[unit][application][learn]") {
    Rig rig;
    rig.open(Mode::edit);
    const model::ControlId fader{"fader-1"};  // cc 7 inout
    const auto before = rig.app->live(fader).positions;
    REQUIRE(rig.app->armLearn(LearnTarget{kKnob, 0}).ok());
    feed(rig, {0xB0, 0x07, 0x64});
    rig.app->frame();
    CHECK_FALSE(rig.app->learnTarget().has_value());
    CHECK(rig.app->live(fader).positions == before);

    feed(rig, {0xB0, 0x07, 0x64});  // disarmed: the fader follows again
    rig.app->frame();
    CHECK(rig.app->live(fader).positions != before);
}

TEST_CASE("learn: LRN-02 a note on channel 2", "[unit][application][learn]") {
    Rig rig;
    rig.open(Mode::edit);
    REQUIRE(rig.app->armLearn(LearnTarget{kKnob, 0}).ok());
    feed(rig, {0x91, 0x3C, 0x64});
    rig.app->frame();
    const auto& note = std::get<model::NoteSpec>(control(rig, kKnob).bindings[0].message);
    CHECK(note.note == 60);
    CHECK(note.channel == 2);
}

TEST_CASE("learn: LRN-03 note off and clock do not qualify", "[unit][application][learn]") {
    Rig rig;
    rig.open(Mode::edit);
    REQUIRE(rig.app->armLearn(LearnTarget{kKnob, 0}).ok());
    feed(rig, {0x81, 0x3C, 0x00});
    feed(rig, {0xF8});
    rig.app->frame();
    CHECK(rig.app->learnTarget().has_value());
    feed(rig, {0xB0, 0x07, 0x10});
    rig.app->frame();
    CHECK_FALSE(rig.app->learnTarget().has_value());
    CHECK(std::get<model::CcSpec>(control(rig, kKnob).bindings[0].message).controller == 7);
}

TEST_CASE("learn: only the first qualifying event of a frame is applied",
          "[unit][application][learn]") {
    Rig rig;
    rig.open(Mode::edit);
    REQUIRE(rig.app->armLearn(LearnTarget{kKnob, 0}).ok());
    feed(rig, {0xB0, 0x0B, 0x01});
    feed(rig, {0xB0, 0x0C, 0x01});
    rig.app->frame();
    CHECK(std::get<model::CcSpec>(control(rig, kKnob).bindings[0].message).controller == 11);
}

TEST_CASE("learn: LRN-08 a program change on a button binding is an out event",
          "[unit][application][learn]") {
    Rig rig;
    rig.open(Mode::edit);
    REQUIRE(rig.app->armLearn(LearnTarget{kButton, 0}).ok());
    feed(rig, {0xC0, 0x05});
    rig.app->frame();
    const auto& b = control(rig, kButton).bindings[0];
    const auto& pc = std::get<model::ProgramChangeSpec>(b.message);
    CHECK(pc.program == 5);
    CHECK(b.direction == model::Direction::out);
}

TEST_CASE("learn: a program change on a knob is a value message without program",
          "[unit][application][learn]") {
    Rig rig;
    rig.open(Mode::edit);
    REQUIRE(rig.app->armLearn(LearnTarget{kKnob, 0}).ok());
    feed(rig, {0xC0, 0x05});
    rig.app->frame();
    CHECK_FALSE(
        std::get<model::ProgramChangeSpec>(control(rig, kKnob).bindings[0].message).program);
}

TEST_CASE("learn: no target binding adds a binding of the first channel",
          "[unit][application][learn]") {
    Rig rig;
    rig.open(Mode::edit);
    REQUIRE(rig.app->armLearn(LearnTarget{kKnob, std::nullopt}).ok());
    CHECK(control(rig, kKnob).bindings.size() == 1);  // created only on capture
    feed(rig, {0xE0, 0x00, 0x40});
    rig.app->frame();
    const auto& bindings = control(rig, kKnob).bindings;
    REQUIRE(bindings.size() == 2);
    CHECK(bindings[1].source == "value");
    CHECK(bindings[1].direction == model::Direction::inout);
    CHECK(std::holds_alternative<model::PitchBendSpec>(bindings[1].message));
    CHECK(bindings[1].id != bindings[0].id);
    rig.app->undo();
    CHECK(control(rig, kKnob).bindings.size() == 1);
}

TEST_CASE("learn: LRN-09 30 s of silence times out with a notice", "[unit][application][learn]") {
    Rig rig;
    rig.open(Mode::edit);
    REQUIRE(rig.app->armLearn(LearnTarget{kKnob, 0}).ok());
    rig.clock.advance(29s);
    rig.app->frame();
    CHECK(rig.app->learnTarget().has_value());
    rig.clock.advance(1s);
    rig.app->frame();
    CHECK_FALSE(rig.app->learnTarget().has_value());
    const auto notice = rig.app->takeNotice();
    REQUIRE(notice.has_value());
    CHECK(notice->code == "learnTimedOut");
    CHECK(notice->text == "No MIDI received");
}

TEST_CASE("learn: cancel, page switch, performance and close cancel it",
          "[unit][application][learn]") {
    Rig rig;
    REQUIRE(rig.app->listProjects().ok());
    auto project = rig.repo.projects.front();
    model::Page second{model::PageId{"page-2"}, "Page 2", {}, project.pages.front().layouts, {}};
    for (auto& layout : second.layouts) {
        layout.second.placements.clear();
    }
    project.pages.push_back(std::move(second));
    REQUIRE(rig.app->openProjectFromMemory(std::move(project), Mode::edit).ok());
    REQUIRE(rig.app->armLearn(LearnTarget{kKnob, 0}).ok());
    rig.app->cancelLearn();
    CHECK_FALSE(rig.app->learnTarget().has_value());

    REQUIRE(rig.app->armLearn(LearnTarget{kKnob, 0}).ok());
    rig.app->setCurrentPage(1);
    CHECK_FALSE(rig.app->learnTarget().has_value());

    REQUIRE(rig.app->armLearn(LearnTarget{kKnob, 0}).ok());
    rig.app->enterPerformance();
    CHECK_FALSE(rig.app->learnTarget().has_value());
    CHECK_FALSE(rig.app->armLearn(LearnTarget{kKnob, 0}).ok());  // Edit Mode only

    rig.app->enterEdit();
    REQUIRE(rig.app->armLearn(LearnTarget{kKnob, 0}).ok());
    REQUIRE(rig.app->closeProject().ok());
    CHECK_FALSE(rig.app->learnTarget().has_value());
}

TEST_CASE("learn: arming refuses a missing control or binding and re-arming replaces the target",
          "[unit][application][learn]") {
    Rig rig;
    rig.open(Mode::edit);
    CHECK_FALSE(rig.app->armLearn(LearnTarget{model::ControlId{"nope"}, 0}).ok());
    CHECK_FALSE(rig.app->armLearn(LearnTarget{kKnob, 5}).ok());
    CHECK_FALSE(rig.app->armLearn(LearnTarget{model::ControlId{"label-1"}, std::nullopt}).ok());
    REQUIRE(rig.app->armLearn(LearnTarget{kKnob, 0}).ok());
    REQUIRE(rig.app->armLearn(LearnTarget{kButton, 0}).ok());
    CHECK(rig.app->learnTarget() == LearnTarget{kButton, 0});
}

TEST_CASE("learn: removing the armed binding cancels learn", "[unit][application][learn]") {
    Rig rig;
    rig.open(Mode::edit);
    REQUIRE(rig.app->armLearn(LearnTarget{kKnob, 0}).ok());
    REQUIRE(rig.app->execute(editing::SetBindingsCommand{kKnob, {}}).ok());
    rig.app->frame();
    CHECK_FALSE(rig.app->learnTarget().has_value());
}
