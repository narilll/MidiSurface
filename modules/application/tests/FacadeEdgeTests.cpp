// The facade's refusals, failures and wrong-mode calls, and the learn and monitor paths the
// scenario tests leave out.
#include "FacadeRig.h"

#include "ms/editing/Commands.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <string>
#include <vector>

using namespace ms;
using namespace ms::application;
using namespace std::chrono_literals;

namespace {

const model::ControlId kKnob{"knob-1"};
const model::ControlId kFader{"fader-1"};
const model::ControlId kButton{"button-2"};

bool noticeWith(Rig& rig, const std::string& code) {
    while (const auto n = rig.app->takeNotice()) {
        if (n->code == code) {
            return true;
        }
    }
    return false;
}

void feed(Rig& rig, std::vector<std::uint8_t> bytes) { rig.host.deliver(bytes); }

}  // namespace

TEST_CASE("application: calls that need another mode do nothing", "[unit][application]") {
    Rig rig;
    rig.app->enterEdit();
    rig.app->enterPerformance();
    rig.app->setCurrentPage(1);
    rig.app->undo();
    rig.app->redo();
    rig.app->pointer(kKnob, rig.event(control_engine::PointerPhase::down, 1, 1));
    rig.app->wheel(kKnob, {});
    rig.app->cancelLearn();
    CHECK(rig.app->closeProject().ok());
    CHECK(rig.app->mode() == Mode::library);
    CHECK(rig.app->clipboard() == nullptr);
    rig.app->setClipboard(editing::Clipboard{});
    REQUIRE(rig.app->clipboard() != nullptr);
    CHECK_FALSE(rig.app->saveFailing());
    CHECK(rig.app->outputStatus() == rig.router.outputStatus());
    CHECK(rig.app->armLearn(LearnTarget{kKnob, 0}).error().code == "app.learn.not_editing");

    rig.openDemo(Mode::edit);
    rig.app->enterEdit();  // already editing
    rig.app->pointer(kKnob, rig.event(control_engine::PointerPhase::down, 1, 1));
    rig.app->wheel(kFader, {});
    CHECK_FALSE(rig.app->live(kKnob).touched);
    rig.app->setCurrentPage(7);  // no such page
    CHECK(rig.app->currentPage() == 0);
    CHECK_FALSE(rig.app->canUndo());
    CHECK_FALSE(rig.app->canRedo());
    rig.app->undo();
    rig.app->redo();
    CHECK_FALSE(
        rig.app->execute(editing::RenameControlCommand{model::ControlId{"nope"}, "x"}).ok());
    CHECK_FALSE(rig.app->canUndo());
}

TEST_CASE("application: the wheel moves a control in performance only", "[unit][application]") {
    Rig rig;
    rig.openDemo(Mode::performance);
    const auto before = rig.app->live(kFader).positions;
    control_engine::WheelEvent wheel;
    wheel.deltaY = -3;
    wheel.timestamp = rig.clock.now();
    rig.app->wheel(kFader, wheel);
    CHECK(rig.app->live(kFader).positions != before);
}

TEST_CASE("application: opening a project can fail in every way", "[unit][application]") {
    Rig rig;
    const auto id = rig.app->listProjects().value().front().id;

    rig.repo.failLoad = true;
    CHECK(rig.app->openProject(id, Mode::edit).error().code == "fake.load_failed");
    rig.repo.failLoad = false;

    rig.repo.loadWarnings.push_back({foundation::IssueSeverity::warning, "W", "", "careful"});
    REQUIRE(rig.app->openProject(id, Mode::edit).ok());
    CHECK(noticeWith(rig, "projectWarnings"));
    rig.repo.loadWarnings.clear();

    const auto demo = rig.app->project();
    CHECK(rig.app->openProjectFromMemory(demo, Mode::library).error().code ==
          "app.open.bad_target");
    CHECK_FALSE(rig.app->openProjectFromMemory(model::Project{}, Mode::edit).ok());
    auto bogus = demo;
    bogus.pages[0].controls[0].type = "bogus";
    const auto refused = rig.app->openProjectFromMemory(bogus, Mode::edit);
    REQUIRE_FALSE(refused.ok());
    CHECK_FALSE(refused.error().issues.empty());
    CHECK(rig.app->project().id == demo.id);  // the open project is untouched
}

TEST_CASE("application: library failures reach the caller or a notice", "[unit][application]") {
    {
        Rig rig;
        rig.repo.failList = true;
        CHECK_FALSE(rig.app->listProjects().ok());
    }
    {
        Rig rig;
        rig.repo.projects.clear();
        rig.repo.failSave = true;
        rig.settings.stored.seededProjects.reset();
        rig.restart();
        const auto listed = rig.app->listProjects();
        CHECK(listed.ok());
        CHECK(listed.value().empty());
        CHECK(noticeWith(rig, ""));
        CHECK_FALSE(rig.settings.stored.seededProjects->size() == 2);  // retried at next launch
        CHECK_FALSE(rig.app->createProject("New").ok());
    }
}

TEST_CASE("application: closing keeps the project open when its save fails",
          "[unit][application]") {
    Rig rig;
    rig.openDemo(Mode::edit);
    CHECK_FALSE(rig.app->hasUnsavedChanges());
    REQUIRE(rig.app->execute(editing::RenameControlCommand{kKnob, "Renamed"}).ok());
    CHECK(rig.app->hasUnsavedChanges());
    rig.repo.failSave = true;
    CHECK_FALSE(rig.app->closeProject().ok());
    CHECK(rig.app->hasUnsavedChanges());
    CHECK(rig.app->mode() == Mode::edit);
    CHECK(rig.app->saveFailing());
    rig.repo.failSave = false;
    CHECK(rig.app->closeProject().ok());
    CHECK(rig.app->mode() == Mode::library);
}

TEST_CASE("application: deleting the open project closes it and forgets its device mapping",
          "[unit][application]") {
    Rig rig;
    rig.openDemo(Mode::edit);
    const auto id = rig.app->project().id;
    REQUIRE(rig.app->selectInput(std::nullopt).ok());  // stores a mapping for the project
    REQUIRE(rig.settings.stored.projects.count(id.value()) == 1);
    CHECK(rig.app->deleteProject(id).ok());
    CHECK(rig.app->mode() == Mode::library);
    CHECK(rig.settings.stored.projects.count(id.value()) == 0);
}

TEST_CASE("application: a settings file that cannot be saved warns", "[unit][application]") {
    Rig rig;
    rig.settings.failSave = true;
    CHECK(rig.app->selectInput(std::nullopt).ok());
    CHECK(rig.app->selectOutput(std::nullopt).ok());
    CHECK(rig.app->takeNotice().has_value());
    CHECK_FALSE(rig.app->setDefaultEndpoints(std::nullopt, std::nullopt).ok());
}

TEST_CASE("application: library operations report load, list, save and name failures",
          "[unit][application][library]") {
    Rig rig;
    const auto id = rig.app->listProjects().value().front().id;

    rig.repo.failLoad = true;
    CHECK_FALSE(rig.app->renameProject(id, "X").ok());
    CHECK_FALSE(rig.app->duplicateProject(id).ok());
    rig.repo.failLoad = false;

    CHECK_FALSE(rig.app->renameProject(id, "").ok());  // an empty name is refused

    rig.repo.failSave = true;
    CHECK_FALSE(rig.app->renameProject(id, "Other").ok());
    CHECK_FALSE(rig.app->duplicateProject(id).ok());
    rig.repo.failSave = false;

    rig.repo.failList = true;
    CHECK_FALSE(rig.app->duplicateProject(id).ok());
    const auto json = rig.app->exportProject(id);
    REQUIRE(json.ok());
    CHECK_FALSE(rig.app->importProject(json.value(), ImportMode::keepBoth).ok());
    rig.repo.failList = false;

    rig.repo.failSave = true;
    CHECK_FALSE(rig.app->importProject(json.value(), ImportMode::replace).ok());
    rig.repo.failSave = false;
    CHECK(rig.app->importProject(json.value(), ImportMode::replace).ok());

    const std::string longName(100, 'n');
    REQUIRE(rig.app->renameProject(id, longName).ok());
    CHECK(rig.app->duplicateProject(id).error().code == "E_LENGTH");
}

TEST_CASE("application: learn takes pressure, pitch bend and program changes",
          "[unit][application][learn]") {
    for (const auto& bytes :
         {std::vector<std::uint8_t>{0xD1, 0x20}, std::vector<std::uint8_t>{0xE1, 0x00, 0x40},
          std::vector<std::uint8_t>{0xC1, 0x05}}) {
        Rig rig;
        rig.openDemo(Mode::edit);
        REQUIRE(rig.app->armLearn(LearnTarget{kKnob, 0}).ok());
        feed(rig, bytes);
        rig.app->frame();
        CHECK_FALSE(rig.app->learnTarget().has_value());
        CHECK(rig.app->canUndo());
    }
}

TEST_CASE("application: learn on a binding with a range keeps it only when it still fits",
          "[unit][application][learn]") {
    Rig rig;
    rig.openDemo(Mode::edit);
    auto bindings = rig.app->project().pages[0].controls[1].bindings;
    REQUIRE(rig.app->project().pages[0].controls[1].id == kKnob);
    bindings[0].range = model::RawRange{0, 16383};
    REQUIRE(rig.app->execute(editing::SetBindingsCommand{kKnob, bindings}).ok());
    REQUIRE(rig.app->armLearn(LearnTarget{kKnob, 0}).ok());
    feed(rig, {0xB0, 0x07, 0x40});  // a 7-bit message cannot keep a 14-bit range
    rig.app->frame();
    CHECK_FALSE(rig.app->project().pages[0].controls[1].bindings[0].range.has_value());
}

TEST_CASE("application: arming learn needs a control with a value", "[unit][application][learn]") {
    Rig rig;
    rig.openDemo(Mode::edit);
    CHECK(rig.app->armLearn(LearnTarget{model::ControlId{"label-1"}, std::nullopt}).error().code ==
          "app.learn.no_channel");
    CHECK(rig.app->armLearn(LearnTarget{model::ControlId{"nope"}, std::nullopt}).error().code ==
          "app.learn.no_control");
    CHECK(rig.app->armLearn(LearnTarget{kKnob, 9}).error().code == "app.learn.no_binding");
}

TEST_CASE("application: the monitor names the control every kind of message drives",
          "[unit][application][monitor]") {
    Rig rig;
    rig.openDemo(Mode::performance);
    for (const auto& bytes :
         {std::vector<std::uint8_t>{0x90, 36, 100}, std::vector<std::uint8_t>{0x80, 36, 0},
          std::vector<std::uint8_t>{0xC0, 0x00}, std::vector<std::uint8_t>{0xE0, 0x00, 0x40},
          std::vector<std::uint8_t>{0xD0, 0x10}, std::vector<std::uint8_t>{0xA0, 60, 10}}) {
        feed(rig, bytes);
    }
    rig.app->frame();
    CHECK(rig.app->monitor().size() >= 5);
    bool named = false;
    for (const auto& e : rig.app->monitor()) {
        named |= !e.control.empty();
    }
    CHECK(named);
}

TEST_CASE("application: the outgoing monitor keeps the last 2000 entries",
          "[unit][application][monitor]") {
    Rig rig;
    rig.openDemo(Mode::performance);
    rig.app->pointer(kFader, rig.event(control_engine::PointerPhase::down, 40, 200));
    for (int i = 0; i < 2100; ++i) {
        rig.app->pointer(
            kFader, rig.event(control_engine::PointerPhase::move, 40, i % 2 == 0 ? 20.0F : 300.0F));
    }
    CHECK(rig.app->monitorCount() > 2000);
    CHECK(rig.app->monitor().size() == 2000);
}
