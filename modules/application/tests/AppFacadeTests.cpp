#include "FacadeRig.h"

#include "ms/controls/BuiltinControls.h"
#include "ms/editing/Commands.h"
#include "ms/storage/ProjectCodec.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <map>
#include <set>
#include <stdexcept>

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

TEST_CASE("application: a fresh install is seeded with the three built-in projects, once",
          "[unit][application]") {
    Rig rig;
    rig.repo.projects.clear();
    rig.settings.stored.seededProjects.reset();
    rig.restart();  // the facade reads the settings once, at construction
    const auto first = rig.app->listProjects();
    REQUIRE(first.ok());
    REQUIRE(first.value().size() == 3);
    REQUIRE(rig.repo.projects.size() == 3);
    CHECK(rig.repo.projects[0].meta.name == "MIDI Mixer");
    CHECK(rig.repo.projects[1].meta.name == "Live Set");
    CHECK(rig.repo.projects[2].meta.name == "Reason");
    CHECK(rig.repo.projects[0].pages.front().controls.size() == 52);
    CHECK(*rig.settings.stored.seededProjects ==
          std::vector<std::string>{"midi-mixer", "live-set", "reason"});

    rig.repo.projects.clear();  // deleted on purpose: they stay away, same run and next launch
    CHECK(rig.app->listProjects().value().empty());
    rig.restart();
    CHECK(rig.app->listProjects().value().empty());
}

TEST_CASE("application: restoring the built-ins adds fresh copies and touches nothing else",
          "[unit][application]") {
    Rig rig;
    rig.settings.stored.seededProjects.reset();
    rig.restart();
    REQUIRE(rig.app->listProjects().value().size() == 3);  // fixture + Live Set + Reason
    const auto before = rig.repo.projects;
    const auto seeded = rig.settings.stored.seededProjects;

    const auto r = rig.app->restoreBuiltinProjects();
    REQUIRE(r.ok());
    CHECK(r.value() == 3);
    const auto notice = rig.app->takeNotice();
    REQUIRE(notice.has_value());
    CHECK(notice->text == "Restored MIDI Mixer, Live Set and Reason");
    REQUIRE(rig.repo.projects.size() == 6);
    for (std::size_t i = 0; i < before.size(); ++i) {
        CHECK(rig.repo.projects[i].id == before[i].id);
        CHECK(rig.repo.projects[i].meta.name == before[i].meta.name);
    }
    CHECK(rig.repo.projects[3].meta.name == "MIDI Mixer");
    CHECK(rig.repo.projects[4].meta.name == "Live Set");
    CHECK(rig.repo.projects[5].meta.name == "Reason");
    CHECK(rig.repo.projects[3].meta.author == "MidiSurface");
    CHECK(rig.repo.projects[4].meta.author == "MidiSurface");
    CHECK(rig.repo.projects[5].meta.author == "MidiSurface");
    CHECK(rig.repo.projects[3].id != rig.repo.projects[4].id);
    CHECK(rig.repo.projects[4].id != before[1].id);
    CHECK(rig.settings.stored.seededProjects == seeded);

    REQUIRE(rig.app->restoreBuiltinProjects().ok());  // again: three more
    CHECK(rig.repo.projects.size() == 9);

    rig.repo.projects.clear();  // works after the seeded ones were deleted
    CHECK(rig.app->restoreBuiltinProjects().value() == 3);
    CHECK(rig.repo.projects.size() == 3);
    CHECK(rig.settings.stored.seededProjects == seeded);
}

TEST_CASE(
    "application: an existing library without the key gets the Live Set and Reason, not the mixer",
    "[unit][application]") {
    Rig rig;  // holds the Demo
    rig.settings.stored.seededProjects.reset();
    rig.restart();
    const auto listed = rig.app->listProjects();
    REQUIRE(listed.ok());
    REQUIRE(listed.value().size() == 3);
    CHECK(listed.value()[0].name == "Demo");
    CHECK(listed.value()[1].name == "Live Set");
    CHECK(listed.value()[2].name == "Reason");
    CHECK(*rig.settings.stored.seededProjects ==
          std::vector<std::string>{"midi-mixer", "live-set", "reason"});
    rig.restart();
    CHECK(rig.app->listProjects().value().size() == 3);  // second launch seeds nothing
}

TEST_CASE("application: a deleted Live Set stays deleted", "[unit][application]") {
    Rig rig;
    rig.settings.stored.seededProjects.reset();
    rig.restart();
    REQUIRE(rig.app->listProjects().ok());
    REQUIRE(rig.repo.projects.size() == 3);
    rig.repo.projects.pop_back();  // Reason
    rig.repo.projects.pop_back();  // Live Set
    rig.restart();
    const auto listed = rig.app->listProjects();
    REQUIRE(listed.ok());
    REQUIRE(listed.value().size() == 1);
    CHECK(listed.value().front().name == "Demo");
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
    demo.pages.push_back(model::Page{model::PageId{"page-2"}, "Page 2", {}, {}, {}});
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
    // Dial centre: below the 18 pt legend row, above the 16 pt value row (DESIGN_SYSTEM §11.1).
    constexpr float cy = 18 + ((106 - 18 - 16) / 2);
    rig.app->enterEdit();
    REQUIRE(rig.app->execute(editing::SetPropertyCommand{id, "touchMode", std::string{"absolute"}})
                .ok());
    rig.app->enterPerformance();
    at(PointerPhase::down, 44 - 30, cy + 30);
    CHECK(value() == 0);
    at(PointerPhase::move, 44 + 30, cy + 30);  // through the gap: stays 0
    at(PointerPhase::up, 44 + 30, cy + 30);
    at(PointerPhase::down, 44 + 30, cy + 30);
    CHECK(value() == 127);
    at(PointerPhase::up, 44 + 30, cy + 30);

    // Feedback: CC 3 = 0 shows the knob at its minimum.
    rig.deliver({0xB0, 0x03, 0x00});
    rig.app->frame();
    CHECK(rig.app->live(id).positions[0] == 0.0);

    // The reported symptom is `invert` (I(p) = 1 - p, DATA_MODEL.md section 2.1), which the
    // owner's project had on that knob: the start of the arc then sends 127.
    rig.app->enterEdit();
    REQUIRE(rig.app->execute(editing::SetPropertyCommand{id, "invert", true}).ok());
    rig.app->enterPerformance();
    at(PointerPhase::down, 44 + 30, cy + 30);  // the end first, so the start is a change
    at(PointerPhase::up, 44 + 30, cy + 30);
    at(PointerPhase::down, 44 - 30, cy + 30);
    CHECK(value() == 127);
    at(PointerPhase::up, 44 - 30, cy + 30);
}

namespace {

const model::Control& find(const model::Project& p, const std::string& id) {
    for (const auto& c : p.pages.front().controls) {
        if (c.id.value() == id) {
            return c;
        }
    }
    // ponytail: throw, not FAIL + abort: MSVC /WX flags code after FAIL as unreachable (C4702)
    throw std::logic_error("no control " + id);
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
    rig.settings.stored.seededProjects.reset();
    rig.restart();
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
    const auto colour = [&](const char* id) {
        for (const auto& c : project.pages.front().controls) {
            if (c.id.value() == id) {
                return c.style.color.value_or("");
            }
        }
        return std::string{};
    };
    CHECK(colour("knob-1-a") == "palette.amber");  // Night Desk U1
    CHECK(colour("mute-3") == "palette.yellow");
    CHECK(colour("rec-8") == "palette.red");
    CHECK(colour("fader-5") == "palette.white");
    CHECK(colour("solo") == "palette.blue");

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

TEST_CASE("application: the seeded Live Set: three pages, channel 2, a clean CC map",
          "[unit][application]") {
    Rig rig;
    rig.repo.projects.clear();
    rig.settings.stored.seededProjects.reset();
    rig.restart();
    const auto listed = rig.app->listProjects();
    REQUIRE(listed.ok());
    REQUIRE(listed.value().size() == 3);
    // openProject runs model and registry validation, as on save.
    const auto opened = rig.app->openProject(listed.value()[1].id, Mode::edit);
    INFO((opened.ok() ? std::string{} : opened.error().code));
    REQUIRE(opened.ok());
    const auto project = rig.app->project();
    CHECK(project.meta.name == "Live Set");
    CHECK(project.meta.author == application::kBuiltinAuthor);  // the library's BUILT-IN tag
    REQUIRE(project.pages.size() == 3);
    CHECK(project.pages[0].name == "Perform");
    CHECK(project.pages[1].name == "Tracks");
    CHECK(project.pages[2].name == "Play");
    const auto count = [&](std::size_t page, const char* type) {
        return std::count_if(project.pages[page].controls.begin(),
                             project.pages[page].controls.end(),
                             [&](const model::Control& c) { return c.type == type; });
    };
    // 7 section legends (groups), the crossfader's end legends A and B (labels), the Scenes control
    CHECK(project.pages[0].controls.size() == 26 + 12 + 1 + 7 + 2 + 1);
    CHECK(count(0, "group") == 7);
    CHECK(count(0, "sceneMorph") == 1);
    CHECK(count(1, "sceneMorph") + count(2, "sceneMorph") == 0);
    for (const auto& c : project.pages[0].controls) {
        CHECK((c.type != "sceneMorph" || c.bindings.empty()));
    }
    CHECK(count(0, "button") == 26);  // 9 transport, 8 scenes, Stop clips, 8 navigate/undo/redo
    CHECK(count(0, "knob") == 12);    // 8 macros + the selected track's 4
    CHECK(count(0, "fader") == 1);    // Crossfader
    CHECK(count(0, "xyPad") == 0);
    // U6: 8 strips of 7 controls, a strip number and its printed underline (a ruled group)
    // each, 8 row legends in the gutter
    CHECK(project.pages[1].controls.size() == (8 * 7) + 8 + 8 + 8);
    CHECK(count(1, "label") == 16);
    CHECK(count(1, "group") == 8);
    CHECK(project.pages[2].controls.size() == 6);  // keys, drums, 2 faders, 2 legends

    // Every binding is on channel 2; each CC is used once, outside 0-13, 64-69 and 120-127,
    // except CC 1 on "Mod".
    std::map<int, std::string> ccs;
    std::map<std::string, int> byName;
    std::set<std::string> ids;
    for (const auto& page : project.pages) {
        for (const auto& c : page.controls) {
            CHECK(ids.insert(c.id.value()).second);
            for (const auto& b : c.bindings) {
                if (const auto* cc = std::get_if<model::CcSpec>(&b.message)) {
                    CHECK(cc->channel == 2);
                    const int n = cc->controller;
                    if (c.name == "Mod") {
                        CHECK(n == 1);
                    } else {
                        CHECK(((n >= 14 && n <= 63) || (n >= 70 && n <= 119)));
                    }
                    CHECK(ccs.emplace(n, c.name + "/" + b.source).second);
                    byName[c.name + "/" + b.source] = n;
                } else if (const auto* n = std::get_if<model::NoteSpec>(&b.message)) {
                    CHECK(n->channel == 2);
                    CHECK_FALSE(n->note.has_value());
                } else {
                    CHECK(std::get<model::PitchBendSpec>(b.message).channel == 2);
                }
                CHECK(b.direction == model::Direction::inout);
            }
        }
    }
    CHECK(byName["Play/value"] == 14);
    CHECK(byName["Tempo +/value"] == 22);
    CHECK(byName["Macro 8/value"] == 30);
    CHECK(byName["Track prev/value"] == 31);
    CHECK(byName["Track next/value"] == 32);
    CHECK(byName["Device prev/value"] == 33);
    CHECK(byName["Device next/value"] == 34);
    CHECK(byName["Page prev/value"] == 35);
    CHECK(byName["Page next/value"] == 36);
    CHECK(byName["Undo/value"] == 37);
    CHECK(byName["Redo/value"] == 38);
    CHECK(byName["Stop clips/value"] == 39);
    CHECK_FALSE(byName.contains("Master/value"));
    CHECK_FALSE(byName.contains("Filter pad/x"));
    CHECK(byName["Sel Volume/value"] == 58);
    CHECK(byName["Sel Pan/value"] == 59);
    CHECK(byName["Sel Send A/value"] == 60);
    CHECK(byName["Sel Send B/value"] == 61);
    CHECK(byName["Scene 1/value"] == 110);
    CHECK(byName["Scene 8/value"] == 117);
    CHECK(byName["Crossfader/value"] == 41);
    for (const auto& page : project.pages) {
        for (const auto& c : page.controls) {
            if (c.type == "fader" && (c.name == "Crossfader" || c.name == "Pitch")) {
                CHECK(std::get<bool>(*c.props.find("doubleTapReset")));
            }
        }
    }
    CHECK(byName["Volume 1/value"] == 42);
    CHECK(byName["Volume 8/value"] == 49);
    CHECK(byName["Pan 1/value"] == 50);
    CHECK(byName["Pan 8/value"] == 57);
    CHECK(byName["Send A 1/value"] == 70);
    CHECK(byName["Send B 8/value"] == 85);
    CHECK(byName["Mute 1/value"] == 86);
    CHECK(byName["Solo 8/value"] == 101);
    CHECK(byName["Arm 8/value"] == 109);
    CHECK(byName["Mod/value"] == 1);
    CHECK(project.pages[2].controls[0].type == "keyboard");
    CHECK(project.pages[2].controls[1].type == "padGrid");

    int toggles = 0;
    for (const auto& page : project.pages) {
        for (const auto& c : page.controls) {
            if (c.type == "button") {
                const bool toggle = c.name.starts_with("Mute ") || c.name.starts_with("Solo ") ||
                                    c.name.starts_with("Arm ") || c.name == "Loop" ||
                                    c.name == "Metronome" || c.name == "Overdub" || c.name == "Rec";
                CHECK(std::get<std::string>(*c.props.find("behavior")) ==
                      (toggle ? "toggle" : "momentary"));
                toggles += toggle ? 1 : 0;
            }
            if (c.type == "fader") {
                const auto* spring = c.props.find("springReturn");
                CHECK((spring != nullptr && std::get<bool>(*spring)) == (c.name == "Pitch"));
            }
        }
    }
    CHECK(toggles == 28);
    // Function colours (Night Desk U1) and the de-duplicated Tracks page (U6).
    std::map<std::string, const model::Control*> named;
    for (const auto& page : project.pages) {
        for (const auto& c : page.controls) {
            named[c.name] = &c;
        }
    }
    const auto colour = [&](const char* name) { return named.at(name)->style.color.value_or(""); };
    CHECK(colour("Play") == "palette.green");
    CHECK(colour("Stop") == "palette.white");
    CHECK(colour("Rec") == "palette.red");
    CHECK(colour("Macro 1") == "palette.amber");
    CHECK(colour("Scene 1") == "palette.green");
    CHECK(colour("Device next") == "palette.amber");
    CHECK(colour("Undo") == "palette.white");
    CHECK(colour("Sel Send B") == "palette.violet");
    CHECK(colour("Send A 3") == "palette.violet");
    CHECK(colour("Mute 4") == "palette.yellow");
    CHECK(colour("Solo 5") == "palette.blue");
    CHECK(colour("Arm 6") == "palette.red");
    CHECK(colour("Keys") == "palette.orange");
    CHECK(named.at("Pan 1")->props.find("label") == nullptr);
    CHECK(named.at("Volume 8")->props.find("label") == nullptr);

    // Placements stay on the canvas and apart, page by page.
    const auto& v = project.layoutVariants.front();
    for (const auto& page : project.pages) {
        const auto& pl = page.layouts.front().second.placements;
        REQUIRE(pl.size() == page.controls.size());
        for (std::size_t i = 0; i < pl.size(); ++i) {
            const auto& a = pl[i].second;
            CHECK((a.x >= 0 && a.y >= 0 && a.x + a.width <= v.canvasWidth &&
                   a.y + a.height <= v.canvasHeight));
            for (std::size_t j = i + 1; j < pl.size(); ++j) {
                const auto& b = pl[j].second;
                CHECK((a.x + a.width <= b.x || b.x + b.width <= a.x || a.y + a.height <= b.y ||
                       b.y + b.height <= a.y));
            }
        }
    }

    const auto decoded =
        storage::ProjectCodec::decode(storage::ProjectCodec::encode(project, rig.types), rig.types);
    REQUIRE(decoded.ok());
    CHECK(decoded.value().project == project);
}

TEST_CASE("application: the seeded Reason template: three pages, channel 2, the design's CC map",
          "[unit][application]") {
    Rig rig;
    rig.repo.projects.clear();
    rig.settings.stored.seededProjects.reset();
    rig.restart();
    const auto listed = rig.app->listProjects();
    REQUIRE(listed.ok());
    REQUIRE(listed.value().size() == 3);
    const auto opened = rig.app->openProject(listed.value()[2].id, Mode::edit);
    INFO((opened.ok() ? std::string{} : opened.error().code));
    REQUIRE(opened.ok());
    const auto project = rig.app->project();
    CHECK(project.meta.name == "Reason");
    CHECK(project.meta.author == application::kBuiltinAuthor);
    CHECK(project.defaults.channel == 2);
    REQUIRE(project.pages.size() == 3);
    CHECK(project.pages[0].name == "Perform");
    CHECK(project.pages[1].name == "Mixer");
    CHECK(project.pages[2].name == "Play");

    std::vector<std::set<int>> ccs(3);
    std::map<std::string, int> byName;
    std::map<std::string, const model::Control*> named;
    std::set<std::string> ids;
    for (std::size_t p = 0; p < project.pages.size(); ++p) {
        std::multiset<int> seen;
        for (const auto& c : project.pages[p].controls) {
            CHECK(ids.insert(c.id.value()).second);
            named[c.name] = &c;
            for (const auto& b : c.bindings) {
                CHECK(b.direction == model::Direction::inout);
                if (const auto* cc = std::get_if<model::CcSpec>(&b.message)) {
                    CHECK(cc->channel == 2);
                    ccs[p].insert(cc->controller);
                    seen.insert(cc->controller);
                    byName[c.name + "/" + b.source] = cc->controller;
                } else if (const auto* n = std::get_if<model::NoteSpec>(&b.message)) {
                    CHECK(n->channel == 2);
                } else {
                    CHECK(std::get<model::PitchBendSpec>(b.message).channel == 2);
                }
            }
        }
        for (const int n : ccs[p]) {  // only the XY pad shares 23 and 24 (with knobs 1 and 2)
            CHECK(seen.count(n) == ((p == 0 && (n == 23 || n == 24)) ? 2U : 1U));
        }
    }
    const auto range = [](int from, int to) {
        std::set<int> out;
        for (int n = from; n <= to; ++n) {
            out.insert(n);
        }
        return out;
    };
    auto perform = range(14, 38);  // transport, tempo, device knobs, navigation, undo/redo
    for (const int n : {39, 40, 58, 59}) {
        perform.insert(n);
    }
    for (const int n : range(110, 117)) {
        perform.insert(n);
    }
    perform.insert(1);  // Perform Mod
    CHECK(ccs[0] == perform);
    auto mixer = range(42, 57);  // levels, pans
    for (const int n : range(70, 106)) {
        mixer.insert(n);  // sends, mute, solo, bank, master, all-off
    }
    CHECK(ccs[1] == mixer);
    CHECK(ccs[2] == std::set<int>{1});

    CHECK(byName["XY pad/x"] == 23);
    CHECK(byName["XY pad/y"] == 24);
    CHECK(named.at("XY pad")->type == "xyPad");
    CHECK(byName["Play/value"] == 14);
    CHECK(byName["Rec/value"] == 16);
    CHECK(byName["Click/value"] == 19);
    CHECK(byName["Device 8/value"] == 30);
    CHECK(byName["Device button 1/value"] == 110);
    CHECK(byName["Bar prev/value"] == 39);
    CHECK(byName["Bar next/value"] == 40);
    CHECK(byName["New Dub/value"] == 58);
    CHECK(byName["New Alt/value"] == 59);
    CHECK(byName["Perform Mod/value"] == 1);
    const auto& pitch = named.at("Perform Pitch")->bindings;
    REQUIRE(pitch.size() == 1);
    CHECK(std::holds_alternative<model::PitchBendSpec>(pitch.front().message));
    CHECK(byName["Level 1/value"] == 42);
    CHECK(byName["Pan 8/value"] == 57);
    CHECK(byName["FX2 8/value"] == 85);
    CHECK(byName["Mute 1/value"] == 86);
    CHECK(byName["Solo 8/value"] == 101);
    CHECK(byName["Bank prev/value"] == 102);
    CHECK(byName["Master/value"] == 104);
    CHECK(byName["All Solo Off/value"] == 106);
    CHECK(byName["Mod/value"] == 1);

    const auto behavior = [&](const char* name) {
        const auto* v = named.at(name)->props.find("behavior");
        REQUIRE(v != nullptr);
        return std::get<std::string>(*v);
    };
    for (const char* name : {"Rec", "Precount", "Loop", "Click", "Mute 1", "Solo 8",
                             "Device button 1", "Device button 8"}) {
        CHECK(behavior(name) == "toggle");
    }
    for (const char* name : {"Play", "Stop", "Tap", "Tempo +", "Track next", "Undo", "Bar prev",
                             "New Dub", "Bank next", "All Mutes Off"}) {
        CHECK(behavior(name) == "momentary");
    }
    // Plain levels and sends; pans keep the bipolar centre.
    CHECK(named.at("Level 1")->props.find("scale") == nullptr);
    CHECK(named.at("Master")->props.find("scale") == nullptr);
    CHECK(named.at("FX1 1")->props.find("scale") == nullptr);
    CHECK(std::get<std::string>(*named.at("Pan 1")->props.find("scale")) == "pan");
    CHECK(named.at("Play")->style.color.value_or("") == "palette.green");
    CHECK(named.at("Rec")->style.color.value_or("") == "palette.red");
    CHECK(named.at("Device 1")->style.color.value_or("") == "palette.amber");
    CHECK(named.at("Mute 4")->style.color.value_or("") == "palette.yellow");
    CHECK(named.at("Solo 5")->style.color.value_or("") == "palette.blue");
    CHECK(named.at("FX1 3")->style.color.value_or("") == "palette.violet");

    const auto& v = project.layoutVariants.front();
    for (const auto& page : project.pages) {
        const auto& pl = page.layouts.front().second.placements;
        REQUIRE(pl.size() == page.controls.size());
        for (std::size_t i = 0; i < pl.size(); ++i) {
            const auto& a = pl[i].second;
            CHECK((a.x >= 0 && a.y >= 0 && a.x + a.width <= v.canvasWidth &&
                   a.y + a.height <= v.canvasHeight));
            for (std::size_t j = i + 1; j < pl.size(); ++j) {
                const auto& b = pl[j].second;
                CHECK((a.x + a.width <= b.x || b.x + b.width <= a.x || a.y + a.height <= b.y ||
                       b.y + b.height <= a.y));
            }
        }
    }

    const auto decoded =
        storage::ProjectCodec::decode(storage::ProjectCodec::encode(project, rig.types), rig.types);
    REQUIRE(decoded.ok());
    CHECK(decoded.value().project == project);
}

TEST_CASE("application: keyboard arp props validate and round-trip through the codec",
          "[unit][application]") {
    Rig rig;
    REQUIRE(rig.app->listProjects().ok());
    auto project = rig.repo.projects.front();
    model::Control kb{model::ControlId{"kb"}, "keyboard", "Keys", {}, {}, {}, {}};
    kb.bindings.push_back(model::Binding{
        model::BindingId{"b1"}, "notes", model::Direction::inout, model::NoteSpec{}, {}});
    project.pages[0].controls.push_back(kb);
    project.pages[0].layouts[0].second.placements.emplace_back(kb.id,
                                                               model::Placement{32, 616, 384, 144});
    const auto roundTrip = [&] {
        REQUIRE(registry::validate(project, rig.types).empty());
        const auto decoded = storage::ProjectCodec::decode(
            storage::ProjectCodec::encode(project, rig.types), rig.types);
        REQUIRE(decoded.ok());
        CHECK(decoded.value().project == project);
    };
    roundTrip();  // defaults: no arp props stored
    auto& props = project.pages[0].controls.back().props;
    props = props.with("arpMode", std::string{"upDown"})
                .with("arpRate", std::string{"1/8T"})
                .with("arpOctaves", std::int64_t{3})
                .with("arpGate", std::int64_t{80});
    roundTrip();
    props = props.with("arpMode", std::string{"sideways"});  // not in the enum
    CHECK_FALSE(registry::validate(project, rig.types).empty());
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

TEST_CASE("application: pointer plays the Feel of the event, unless haptics are off",
          "[unit][application]") {
    Rig rig;
    rig.openDemo(Mode::performance);
    using control_engine::Feel;
    using control_engine::PointerPhase;
    const model::ControlId toggle{"button-1"};
    CHECK(rig.app->hapticsAvailable());
    CHECK(rig.app->hapticsEnabled());  // absent: on
    rig.app->pointer(toggle, rig.event(PointerPhase::down, 10, 10));
    rig.app->pointer(toggle, rig.event(PointerPhase::up, 10, 10));
    CHECK(rig.haptics.played == std::vector<Feel>{Feel::toggle});

    rig.haptics.isAvailable = false;
    CHECK_FALSE(rig.app->hapticsAvailable());

    rig.app->setHapticsEnabled(false);
    CHECK_FALSE(rig.app->hapticsEnabled());
    CHECK(rig.settings.stored.haptics == false);
    rig.app->pointer(toggle, rig.event(PointerPhase::down, 10, 10));
    rig.app->pointer(toggle, rig.event(PointerPhase::up, 10, 10));
    CHECK(rig.haptics.played.size() == 1);

    rig.restart();  // the setting survives a relaunch
    CHECK_FALSE(rig.app->hapticsEnabled());
    rig.app->setHapticsEnabled(true);
    CHECK(rig.settings.stored.haptics == true);

    rig.app->enterEdit();  // nothing plays outside performance
    rig.app->pointer(toggle, rig.event(PointerPhase::down, 10, 10));
    CHECK(rig.haptics.played.size() == 1);
}

TEST_CASE("application: the repeat tempo is clamped, stored and used by the engine",
          "[unit][application]") {
    Rig rig;
    CHECK(rig.app->repeatTempo() == 120);  // absent: 120
    rig.app->setRepeatTempo(500);
    CHECK(rig.app->repeatTempo() == 300);
    CHECK(rig.settings.stored.repeatTempo == 300);
    rig.app->setRepeatTempo(5);
    CHECK(rig.app->repeatTempo() == 20);
    rig.settings.stored.repeatTempo = 999;  // hand-edited file
    rig.restart();
    CHECK(rig.app->repeatTempo() == 300);

    // A padGrid with REPEAT on retriggers every 1/16: 50 ms at 300 BPM (125 ms at 120).
    auto demo = rig.repo.projects.front();
    auto grid = fixture::control(
        "pg", "padGrid", "Drums",
        {fixture::binding("notes", model::Direction::inout, model::NoteSpec{std::uint8_t{1}, {}})});
    grid.props = {};  // padGrid has no label property
    demo.pages.front().controls.push_back(std::move(grid));
    demo.pages.front().layouts.front().second.placements.emplace_back(
        model::ControlId{"pg"}, model::Placement{700, 100, 272, 272});
    const auto hits = [&](int bpm) {
        rig.settings.stored.repeatTempo = bpm;
        rig.restart();  // the stored tempo is pushed at start
        REQUIRE(rig.app->listProjects().ok());
        const auto opened = rig.app->openProjectFromMemory(demo, Mode::performance);
        INFO((opened.ok() ? std::string{} : opened.error().message));
        REQUIRE(opened.ok());
        rig.sender.sent.clear();
        const model::ControlId pg{"pg"};
        const auto tap = [&](control_engine::PointerId id, control_engine::PointerPhase phase,
                             float x, float y) {
            auto e = rig.event(phase, x, y);
            e.pointerId = id;
            e.controlSize = {272, 272};
            rig.app->pointer(pg, e);
        };
        tap(1, control_engine::PointerPhase::down, 244, 48);  // RPT
        tap(1, control_engine::PointerPhase::up, 244, 48);
        tap(2, control_engine::PointerPhase::down, 30, 240);  // pad 0
        rig.clock.advance(std::chrono::milliseconds{60});
        rig.app->frame();
        const auto n = rig.sender.sent.size();
        tap(2, control_engine::PointerPhase::up, 30, 240);
        return n;
    };
    CHECK(hits(300) == 3);  // on, then off + on
    CHECK(hits(120) == 1);  // on only
}

TEST_CASE("application: the built-in templates show volume faders, sends and pans in dB and pan",
          "[unit][application]") {
    Rig rig;
    rig.repo.projects.clear();
    rig.settings.stored.seededProjects.reset();
    rig.restart();
    const auto listed = rig.app->listProjects();
    REQUIRE(listed.ok());
    const auto scale = [](const model::Project& p, std::size_t page, const std::string& id) {
        for (const auto& c : p.pages[page].controls) {
            if (c.id.value() == id || c.name == id) {
                const auto* v = c.props.find("scale");
                return v != nullptr ? std::get<std::string>(*v) : std::string{};
            }
        }
        return std::string{"missing"};
    };
    const auto restsAt0 = [](const model::Project& p, const std::string& name,
                             std::size_t page = 1) {
        for (const auto& c : p.pages[page].controls) {
            if (c.name == name) {
                const auto* v = c.props.find("defaultValue");
                return v != nullptr && std::get<double>(*v) == 108.0 / 127.0;
            }
        }
        return false;
    };
    REQUIRE(rig.app->openProject(listed.value().front().id, Mode::edit).ok());
    auto project = rig.app->project();
    CHECK(scale(project, 0, "fader-1") == "liveVolume");
    const auto restsAtZeroDb = [&](const std::string& id) {
        for (const auto& c : project.pages[0].controls) {
            if (c.id.value() == id) {
                const auto* v = c.props.find("defaultValue");
                return v != nullptr && std::get<double>(*v) == 108.0 / 127.0;
            }
        }
        return false;
    };
    CHECK(restsAtZeroDb("fader-1"));
    CHECK(restsAtZeroDb("fader-master"));
    CHECK(scale(project, 0, "fader-master") == "liveVolume");
    REQUIRE(rig.app->openProject(listed.value()[1].id, Mode::edit).ok());
    project = rig.app->project();
    for (int i = 1; i <= 8; ++i) {
        const auto n = std::to_string(i);
        CHECK(scale(project, 1, "Volume " + n) == "liveVolume");
        CHECK(restsAt0(project, "Volume " + n));
        CHECK(scale(project, 1, "Send A " + n) == "liveSend");
        CHECK(scale(project, 1, "Send B " + n) == "liveSend");
        CHECK(scale(project, 1, "Pan " + n) == "pan");
    }
    CHECK(scale(project, 0, "Sel Volume") == "liveVolume");
    CHECK(restsAt0(project, "Sel Volume", 0));
    CHECK(scale(project, 0, "Sel Pan") == "pan");
    CHECK(scale(project, 0, "Sel Send B") == "liveSend");
    CHECK(scale(project, 0, "Crossfader").empty());
}

TEST_CASE("application: a stored preset survives encode and decode", "[unit][application]") {
    registry::ControlTypeRegistry types;
    control_engine::BehaviorRegistry behaviors;
    controls::registerBuiltinControls(types, behaviors);
    model::Project p = model::newProject("T");
    const auto k = editing::newControl(*types.find("knob"), p);
    p = editing::AddControlCommand(p.pages[0].id, k, model::LayoutVariantId{"default"},
                                   {0, 0, 80, 80})
            .apply(p)
            .value();
    p = editing::StorePresetCommand{"scene-1", "One", {{k.id, {{"value", 0.25}}}}}.apply(p).value();
    const auto decoded =
        storage::ProjectCodec::decode(storage::ProjectCodec::encode(p, types), types);
    REQUIRE(decoded.ok());
    CHECK(decoded.value().project.presets == p.presets);
}
