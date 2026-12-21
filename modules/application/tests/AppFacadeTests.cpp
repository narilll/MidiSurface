#include "FacadeRig.h"

#include "ms/editing/Commands.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>

using namespace ms;
using namespace ms::application;
using namespace std::chrono_literals;

namespace {

const model::ControlId kKnob{"knob-1"};

}  // namespace

TEST_CASE("application: starts in the library and idles safely", "[unit][application]") {
    Rig rig;
    CHECK(rig.app->mode() == Mode::library);
    rig.app->frame();
    CHECK(rig.app->saveNow());
    CHECK_FALSE(rig.app->canUndo());
    CHECK_FALSE(rig.app->takeNotice().has_value());
    CHECK_FALSE(rig.app->execute(editing::RenameControlCommand{kKnob, "x"}).ok());
}

TEST_CASE("application: the MIDI Mixer is seeded once, into an empty library only",
          "[unit][application]") {
    Rig rig;
    rig.repo.projects.clear();
    const auto first = rig.app->listProjects();
    REQUIRE(first.ok());
    REQUIRE(first.value().size() == 1);
    CHECK(first.value().front().name == "MIDI Mixer");
    REQUIRE(rig.repo.projects.size() == 1);
    const auto& page = rig.repo.projects.front().pages.front();
    CHECK(page.controls.size() == 52);
    CHECK(page.layouts.front().second.placements.size() == 52);

    rig.repo.projects.clear();
    const auto second = rig.app->listProjects();
    REQUIRE(second.ok());
    CHECK(second.value().empty());
}

TEST_CASE("application: a library that is not empty gets no demo", "[unit][application]") {
    Rig rig;
    rig.repo.projects.clear();
    model::Project mine;
    mine.id = model::ProjectId{"mine"};
    mine.meta.name = "Mine";
    rig.repo.projects.push_back(mine);
    const auto listed = rig.app->listProjects();
    REQUIRE(listed.ok());
    REQUIRE(listed.value().size() == 1);
    CHECK(listed.value().front().name == "Mine");
}

TEST_CASE("application: opening the demo compiles it and sets the mode", "[unit][application]") {
    Rig rig;
    rig.openDemo(Mode::edit);
    CHECK(rig.app->mode() == Mode::edit);
    CHECK(rig.app->project().meta.name == "Demo");
    CHECK(rig.app->compiled().channelOf(kKnob, "value").has_value());
    CHECK(rig.app->compiled().channelOf(model::ControlId{"xyPad-1"}, "y").has_value());
    CHECK_FALSE(rig.keepAwake.on);
    CHECK(rig.app->live(kKnob).positions[0] == 0.0);
}

TEST_CASE("application: entering and leaving performance toggles keep-awake",
          "[unit][application]") {
    Rig rig;
    rig.openDemo(Mode::edit);
    rig.app->enterPerformance();
    CHECK(rig.app->mode() == Mode::performance);
    CHECK(rig.keepAwake.on);
    rig.app->enterEdit();
    CHECK(rig.app->mode() == Mode::edit);
    CHECK_FALSE(rig.keepAwake.on);
    rig.app->enterPerformance();
    rig.app->suspend();
    CHECK_FALSE(rig.keepAwake.on);
    rig.app->resume();
    CHECK(rig.keepAwake.on);
    CHECK(rig.app->closeProject().ok());
    CHECK(rig.app->mode() == Mode::library);
    CHECK_FALSE(rig.keepAwake.on);
}

TEST_CASE("application: a drag on the demo knob sends CC 74", "[unit][application]") {
    Rig rig;
    rig.openDemo(Mode::performance);
    using control_engine::PointerPhase;
    rig.app->pointer(kKnob, rig.event(PointerPhase::down, 60, 70));
    rig.app->pointer(kKnob, rig.event(PointerPhase::move, 60, 10));
    rig.app->pointer(kKnob, rig.event(PointerPhase::up, 60, 10));
    rig.app->frame();
    REQUIRE_FALSE(rig.sender.sent.empty());
    const auto bytes = rig.lastSent();
    REQUIRE(bytes.size() == 3);
    CHECK(bytes[0] == 0xB0);
    CHECK(bytes[1] == 0x4A);
    CHECK(rig.app->live(kKnob).positions[0] > 0.0);
}

TEST_CASE("application: inbound CC 74 sets the knob and sends nothing back",
          "[unit][application]") {
    Rig rig;
    rig.openDemo(Mode::performance);
    rig.deliver({0xB0, 0x4A, 0x7F});
    rig.app->frame();
    CHECK(rig.app->live(kKnob).positions[0] == 1.0);
    rig.deliver({0xB0, 0x4A, 0x00});
    rig.app->frame();
    CHECK(rig.app->live(kKnob).positions[0] == 0.0);
    CHECK(rig.sender.sent.empty());
}

TEST_CASE("application: an edit is autosaved 2 s after it, not before", "[unit][application]") {
    Rig rig;
    rig.openDemo(Mode::edit);
    const auto before = rig.repo.saves;
    REQUIRE(rig.app->execute(editing::RenameControlCommand{kKnob, "Cutoff 2"}).ok());
    rig.clock.advance(1s);
    rig.app->frame();
    CHECK(rig.repo.saves == before);
    rig.clock.advance(1s);
    rig.app->frame();
    CHECK(rig.repo.saves == before + 1);
    CHECK(rig.repo.projects.front().pages.front().controls[1].name == "Cutoff 2");
    rig.clock.advance(5s);
    rig.app->frame();
    CHECK(rig.repo.saves == before + 1);  // nothing left to save
}

TEST_CASE("application: undo restores the document and redo reapplies it", "[unit][application]") {
    Rig rig;
    rig.openDemo(Mode::edit);
    const auto original = rig.app->project();
    REQUIRE(rig.app->execute(editing::RenameControlCommand{kKnob, "Renamed"}).ok());
    CHECK(rig.app->canUndo());
    rig.app->undo();
    CHECK(rig.app->project() == original);
    CHECK(rig.app->canRedo());
    rig.app->redo();
    CHECK(rig.app->project().pages.front().controls[1].name == "Renamed");
}

TEST_CASE("application: values survive an edit, keyed by control and channel",
          "[unit][application]") {
    Rig rig;
    rig.openDemo(Mode::edit);
    rig.deliver({0xB0, 0x4A, 0x7F});
    rig.app->frame();
    REQUIRE(rig.app->live(kKnob).positions[0] == 1.0);
    REQUIRE(rig.app->execute(editing::RenameControlCommand{kKnob, "Renamed"}).ok());
    CHECK(rig.app->live(kKnob).positions[0] == 1.0);
}

TEST_CASE("application: a page switch releases held pads", "[unit][application]") {
    Rig rig;
    REQUIRE(rig.app->listProjects().ok());
    auto demo = rig.repo.projects.front();
    demo.pages.push_back(model::Page{model::PageId{"page-2"}, "Page 2", {}, {}});
    REQUIRE(rig.app->openProjectFromMemory(demo, Mode::performance).ok());
    const model::ControlId pad{"drumPad-1"};
    rig.app->pointer(pad, rig.event(control_engine::PointerPhase::down, 10, 10));
    rig.app->frame();
    REQUIRE_FALSE(rig.sender.sent.empty());
    CHECK(rig.lastSent()[0] == 0x90);
    rig.app->setCurrentPage(1);
    CHECK(rig.app->currentPage() == 1);
    const auto off = rig.lastSent();
    CHECK(off[1] == 36);
    CHECK((off[0] == 0x80 || (off[0] == 0x90 && off[2] == 0)));
}

TEST_CASE("application: a failed save leaves an error notice and keeps the edit",
          "[unit][application]") {
    Rig rig;
    rig.openDemo(Mode::edit);
    REQUIRE(rig.app->execute(editing::RenameControlCommand{kKnob, "Renamed"}).ok());
    rig.repo.failSave = true;
    CHECK_FALSE(rig.app->saveNow());
    const auto notice = rig.app->takeNotice();
    REQUIRE(notice.has_value());
    CHECK(notice->severity == Notice::Severity::error);
    rig.repo.failSave = false;
    CHECK(rig.app->closeProject().ok());  // still dirty: saves now
    CHECK(rig.repo.projects.front().pages.front().controls[1].name == "Renamed");
    CHECK(rig.app->mode() == Mode::library);
}

TEST_CASE("application: close keeps the project open when its save fails, one notice only",
          "[unit][application]") {
    Rig rig;
    rig.openDemo(Mode::edit);
    REQUIRE(rig.app->execute(editing::RenameControlCommand{kKnob, "Renamed"}).ok());
    rig.repo.failSave = true;
    for (int i = 0; i < 5; ++i) {  // autosave retries
        rig.clock.advance(2s);
        rig.app->frame();
    }
    CHECK_FALSE(rig.app->closeProject().ok());
    CHECK(rig.app->mode() == Mode::edit);
    CHECK(rig.app->project().pages.front().controls[1].name == "Renamed");
    CHECK(rig.app->canUndo());
    REQUIRE(rig.app->takeNotice().has_value());
    CHECK_FALSE(rig.app->takeNotice().has_value());

    rig.repo.failSave = false;
    CHECK(rig.app->closeProject().ok());
    CHECK(rig.app->mode() == Mode::library);
    CHECK(rig.repo.projects.front().pages.front().controls[1].name == "Renamed");
}

TEST_CASE("application: MIDI received in the library is not applied on open",
          "[unit][application]") {
    Rig rig;
    REQUIRE(rig.app->listProjects().ok());
    rig.deliver({0xB0, 0x4A, 0x7F});  // arrives while the library is shown
    rig.openDemo(Mode::performance);
    const auto opened = rig.app->live(kKnob).positions[0];
    rig.app->frame();
    CHECK(rig.app->live(kKnob).positions[0] == opened);
    rig.deliver({0xB0, 0x4A, 0x7F});
    rig.app->frame();
    CHECK(rig.app->live(kKnob).positions[0] == 1.0);
}

TEST_CASE("application: the current page stays in range after undo, redo and execute",
          "[unit][application]") {
    Rig rig;
    rig.openDemo(Mode::edit);
    const model::PageId second{"page-2"};
    REQUIRE(rig.app->execute(editing::AddPageCommand{second, "Two"}).ok());
    rig.app->setCurrentPage(1);
    REQUIRE(rig.app->currentPage() == 1);

    rig.app->undo();  // the page is gone
    CHECK(rig.app->currentPage() == 0);

    rig.app->redo();
    rig.app->setCurrentPage(1);
    REQUIRE(rig.app->execute(editing::DeletePageCommand{second}).ok());
    CHECK(rig.app->currentPage() == 0);
}

// Owner report (iPad to Mac): the knob at zero sent the maximum. A knob added in the editor with a
// CC 3 binding, played by touch in both touch modes, then fed back: no inversion without `invert`.
TEST_CASE("application: a new knob on CC 3 sends 0 at its minimum and rises clockwise",
          "[unit][application]") {
    Rig rig;
    rig.openDemo(Mode::edit);
    const auto& project = rig.app->project();
    auto knob = editing::newControl(*rig.types.find("knob"), project);
    const auto id = knob.id;
    knob.bindings.front().message = model::CcSpec{std::nullopt, 3};
    REQUIRE(rig.app
                ->execute(editing::AddControlCommand{
                    project.pages[0].id, knob, project.layoutVariants[0].id, {600, 400, 88, 106}})
                .ok());
    rig.app->enterPerformance();
    using control_engine::PointerPhase;
    const auto at = [&](PointerPhase phase, float x, float y) {
        auto e = rig.event(phase, x, y);
        e.controlSize = {88, 106};
        e.kind = control_engine::PointerKind::touch;
        rig.app->pointer(id, e);
        rig.app->frame();
    };
    const auto value = [&] {
        const auto bytes = rig.lastSent();
        REQUIRE(bytes.size() == 3);
        CHECK(bytes[0] == 0xB0);
        CHECK(bytes[1] == 3);
        return int{bytes[2]};
    };

    // Relative (default): up increases from 0.
    at(PointerPhase::down, 44, 60);
    at(PointerPhase::move, 44, 50);
    const int small = value();
    at(PointerPhase::move, 44, 0);
    const int larger = value();
    at(PointerPhase::up, 44, 0);
    CHECK(small > 0);
    CHECK(small < 20);
    CHECK(larger > small);
    CHECK(rig.app->live(id).positions[0] == Catch::Approx(larger / 127.0).margin(0.01));

    // Absolute: the start of the arc (7:30) sends 0, the end (4:30) sends 127.
    rig.app->enterEdit();
    REQUIRE(rig.app->execute(editing::SetPropertyCommand{id, "touchMode", std::string{"absolute"}})
                .ok());
    rig.app->enterPerformance();
    at(PointerPhase::down, 44 - 30, 44 + 30);
    CHECK(value() == 0);
    at(PointerPhase::move, 44 + 30, 44 + 30);  // through the gap: stays 0
    at(PointerPhase::up, 44 + 30, 44 + 30);
    at(PointerPhase::down, 44 + 30, 44 + 30);
    CHECK(value() == 127);
    at(PointerPhase::up, 44 + 30, 44 + 30);

    // Feedback: CC 3 = 0 shows the knob at its minimum.
    rig.deliver({0xB0, 0x03, 0x00});
    rig.app->frame();
    CHECK(rig.app->live(id).positions[0] == 0.0);

    // The reported symptom is `invert` (I(p) = 1 - p, DATA_MODEL.md section 2.1), which the
    // owner's project had on that knob: the start of the arc then sends 127.
    rig.app->enterEdit();
    REQUIRE(rig.app->execute(editing::SetPropertyCommand{id, "invert", true}).ok());
    rig.app->enterPerformance();
    at(PointerPhase::down, 44 + 30, 44 + 30);  // the end first, so the start is a change
    at(PointerPhase::up, 44 + 30, 44 + 30);
    at(PointerPhase::down, 44 - 30, 44 + 30);
    CHECK(value() == 127);
    at(PointerPhase::up, 44 - 30, 44 + 30);
}

namespace {

const model::Control& find(const model::Project& p, const std::string& id) {
    for (const auto& c : p.pages.front().controls) {
        if (c.id.value() == id) {
            return c;
        }
    }
    FAIL("no control " << id);
    std::abort();
}

int number(const model::Project& p, const std::string& id) {
    const auto& target = find(p, id).bindings.front().message;
    if (const auto* cc = std::get_if<model::CcSpec>(&target)) {
        return cc->controller;
    }
    return std::get<model::NoteSpec>(target).note.value_or(0);
}

}  // namespace

TEST_CASE("application: the seeded MIDI Mixer has the MIDImix layout and map",
          "[unit][application]") {
    Rig rig;
    rig.repo.projects.clear();
    const auto listed = rig.app->listProjects();
    REQUIRE(listed.ok());
    // openProject runs model and registry validation, the same the library uses on save.
    const auto opened = rig.app->openProject(listed.value().front().id, Mode::edit);
    INFO((opened.ok() ? std::string{} : opened.error().code));
    REQUIRE(opened.ok());
    const auto& project = rig.app->project();

    REQUIRE(project.pages.size() == 1);
    CHECK(project.pages.front().name == "Mixer");
    CHECK(project.meta.name == "MIDI Mixer");
    CHECK(project.pages.front().controls.size() == 52);

    CHECK(number(project, "knob-1-a") == 16);
    CHECK(number(project, "fader-5") == 49);
    CHECK(number(project, "fader-master") == 62);
    CHECK(number(project, "mute-3") == 7);
    CHECK(number(project, "rec-8") == 24);
    CHECK(number(project, "solo") == 27);

    const auto& variant = project.layoutVariants.front();
    const auto& placements = project.pages.front().layouts.front().second.placements;
    REQUIRE(placements.size() == 52);
    for (std::size_t i = 0; i < placements.size(); ++i) {
        const auto& a = placements[i].second;
        CHECK(a.x >= 0);
        CHECK(a.y >= 0);
        CHECK(a.x + a.width <= variant.canvasWidth);
        CHECK(a.y + a.height <= variant.canvasHeight);
        for (std::size_t j = i + 1; j < placements.size(); ++j) {
            const auto& b = placements[j].second;
            const bool apart = a.x + a.width <= b.x || b.x + b.width <= a.x ||
                               a.y + a.height <= b.y || b.y + b.height <= a.y;
            CHECK(apart);
        }
    }
}

TEST_CASE("application: a new project is blank", "[unit][application]") {
    Rig rig;
    const auto created = rig.app->createProject("Untitled");
    REQUIRE(created.ok());
    REQUIRE(rig.app->openProject(created.value(), Mode::edit).ok());
    const auto& project = rig.app->project();
    CHECK(project.meta.name == "Untitled");
    REQUIRE(project.pages.size() == 1);
    CHECK(project.pages.front().controls.empty());
}
