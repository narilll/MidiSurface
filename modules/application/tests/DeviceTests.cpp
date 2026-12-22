#include "FacadeRig.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <string>

using namespace ms;
using namespace ms::application;
using namespace std::chrono_literals;

namespace {

const model::ControlId kKnob{"knob-1"};
const routing::EndpointRef kSynthIn{"101", "Synth"};
const routing::EndpointRef kSynthOut{"102", "Synth"};
const routing::EndpointRef kPadsIn{"201", "Pads"};

storage::EndpointRef stored(const routing::EndpointRef& e) { return {e.identifier, e.name}; }

void plug(Rig& rig, const routing::EndpointRef& ref, routing::Direction direction) {
    rig.directory.add(routing::EndpointInfo{ref, direction, false});
}

// The demo's id and default port, seeding the library.
std::pair<std::string, std::string> demoKey(Rig& rig) {
    const auto listed = rig.app->listProjects();
    REQUIRE(listed.ok());
    const auto& demo = rig.repo.projects.front();
    return {demo.id.value(), demo.defaults.port.value()};
}

}  // namespace

TEST_CASE("application: the endpoint choice of a project survives a new facade",
          "[unit][application]") {
    Rig rig;
    plug(rig, kSynthIn, routing::Direction::input);
    plug(rig, kSynthOut, routing::Direction::output);
    const auto [id, port] = demoKey(rig);
    rig.openDemo(Mode::edit);
    REQUIRE(rig.app->selectInput(kSynthIn).ok());
    REQUIRE(rig.app->selectOutput(kSynthOut).ok());
    CHECK(rig.settings.stored.projects[id][port] ==
          storage::PortEndpoints{stored(kSynthIn), stored(kSynthOut)});
    CHECK_FALSE(rig.settings.stored.defaultInput.has_value());
    REQUIRE(rig.app->closeProject().ok());
    // The library uses the defaults: none stored means All devices (MIDI_SPEC.md §12.6).
    CHECK(rig.app->selectedInput() == routing::allDevices());

    rig.restart();
    rig.openDemo(Mode::performance);
    CHECK(rig.app->selectedInput() == kSynthIn);
    CHECK(rig.app->selectedOutput() == kSynthOut);
    CHECK(rig.app->inputStatus() == routing::PortStatus::connected);
}

TEST_CASE("application: closing never signals a change while a closed project looks open",
          "[unit][application]") {
    Rig rig;
    plug(rig, kSynthIn, routing::Direction::input);
    rig.openDemo(Mode::edit);
    REQUIRE(rig.app->selectInput(kSynthIn).ok());
    int open = 0;
    const auto connection = rig.app->changed.connect([&] {
        if (rig.app->mode() != Mode::library) {
            ++open;  // reading project() here crashed when the history was already gone
        }
    });
    REQUIRE(rig.app->closeProject().ok());  // the defaults (All devices) replace the input
    CHECK(rig.app->selectedInput() == routing::allDevices());
    CHECK(open == 0);
}

TEST_CASE("application: an unmapped project and the library use the default endpoints",
          "[unit][application]") {
    Rig rig;
    plug(rig, kSynthIn, routing::Direction::input);
    plug(rig, kSynthOut, routing::Direction::output);
    REQUIRE(rig.app->setDefaultEndpoints(kSynthIn, kSynthOut).ok());
    CHECK(rig.settings.stored.defaultInput == stored(kSynthIn));
    CHECK(rig.app->defaultOutput() == kSynthOut);
    CHECK(rig.app->selectedInput() == kSynthIn);  // no project open: in effect at once

    rig.restart();
    CHECK(rig.app->selectedOutput() == kSynthOut);
    const auto created = rig.app->createProject("Untitled");
    REQUIRE(created.ok());
    REQUIRE(rig.app->openProject(created.value(), Mode::edit).ok());
    CHECK(rig.app->selectedInput() == kSynthIn);
    CHECK(rig.app->selectedOutput() == kSynthOut);
    CHECK(rig.settings.stored.projects.empty());  // nothing stored until the user chooses
}

TEST_CASE("application: a choice in one direction keeps the default of the other",
          "[unit][application]") {
    Rig rig;
    plug(rig, kSynthIn, routing::Direction::input);
    plug(rig, kSynthOut, routing::Direction::output);
    plug(rig, kPadsIn, routing::Direction::input);
    REQUIRE(rig.app->setDefaultEndpoints(kSynthIn, kSynthOut).ok());
    const auto [id, port] = demoKey(rig);
    rig.openDemo(Mode::edit);
    REQUIRE(rig.app->selectInput(kPadsIn).ok());
    CHECK(rig.settings.stored.projects[id][port] ==
          storage::PortEndpoints{stored(kPadsIn), stored(kSynthOut)});
    CHECK(rig.settings.stored.defaultInput == stored(kSynthIn));  // defaults untouched
    REQUIRE(rig.app->closeProject().ok());
    CHECK(rig.app->selectedInput() == kSynthIn);
}

TEST_CASE("application: a selection with no project open sets the default", "[unit][application]") {
    Rig rig;
    plug(rig, kSynthIn, routing::Direction::input);
    REQUIRE(rig.app->selectInput(kSynthIn).ok());
    CHECK(rig.app->defaultInput() == kSynthIn);
    CHECK(rig.settings.stored.defaultInput == stored(kSynthIn));
}

TEST_CASE("application: a match by name rewrites the stored identifier", "[unit][application]") {
    Rig rig;
    const auto [id, port] = demoKey(rig);
    rig.settings.stored.projects[id][port].input = storage::EndpointRef{"999", "Synth"};
    rig.restart();
    rig.openDemo(Mode::edit);
    CHECK(rig.app->inputStatus() == routing::PortStatus::missing);
    CHECK(rig.settings.stored.projects[id][port].input->identifier == "999");

    plug(rig, kSynthIn, routing::Direction::input);  // the same device, a new identifier
    CHECK(rig.app->inputStatus() == routing::PortStatus::connected);
    CHECK(rig.settings.stored.projects[id][port].input == stored(kSynthIn));
}

TEST_CASE("application: damaged settings give one settingsReset notice", "[unit][application]") {
    Rig rig;
    rig.settings.resetOnLoad = true;
    rig.restart();
    const auto notice = rig.app->takeNotice();
    REQUIRE(notice.has_value());
    CHECK(notice->code == "settingsReset");
    CHECK(notice->severity == Notice::Severity::warning);
    CHECK_FALSE(rig.app->takeNotice().has_value());
}

TEST_CASE("application: values and page are restored on open", "[unit][application]") {
    Rig rig;
    REQUIRE(rig.app->listProjects().ok());
    auto demo = rig.repo.projects.front();
    demo.pages.push_back(model::Page{model::PageId{"page-2"}, "Page 2", {}, {}, {}});
    rig.repo.projects.front() = demo;
    auto& state = rig.runtimeState.states[demo.id.value()];
    state.currentPage = "page-2";
    state.values["knob-1"]["value"] = 0.25;
    state.values["xyPad-1"]["y"] = 1.5;       // clamped
    state.values["button-1"]["value"] = 0.7;  // toggle: rounded
    state.values["drumPad-1"]["value"] = 1;   // gate: never restored
    state.values["gone"]["value"] = 1;        // unknown control: ignored
    rig.openDemo(Mode::performance);
    CHECK(rig.app->currentPage() == 1);
    CHECK(rig.app->live(kKnob).positions[0] == 0.25);
    CHECK(rig.app->live(model::ControlId{"xyPad-1"}).positions[1] == 1.0);
    CHECK(rig.app->live(model::ControlId{"button-1"}).positions[0] == 1.0);
    CHECK(rig.app->live(model::ControlId{"drumPad-1"}).positions[0] == 0.0);
    CHECK(rig.sender.sent.empty());  // restoring sends nothing

    const auto saves = rig.runtimeState.saves;
    rig.app->frame();
    rig.clock.advance(5s);
    rig.app->frame();
    CHECK(rig.runtimeState.saves == saves);  // restoring is not a value change
}

TEST_CASE("application: a keyboard's octave shift is runtime state, not a project edit",
          "[unit][application]") {
    Rig rig;
    REQUIRE(rig.app->listProjects().ok());
    auto demo = rig.repo.projects.front();
    model::Control kb{model::ControlId{"kb"}, "keyboard", "Keys", {}, {}, {}, {}};
    kb.bindings.push_back(model::Binding{
        model::BindingId{"b1"}, "notes", model::Direction::inout, model::NoteSpec{}, {}});
    demo.pages[0].controls.push_back(kb);
    demo.pages[0].layouts[0].second.placements.emplace_back(kb.id,
                                                            model::Placement{32, 616, 384, 144});
    model::Control pg{model::ControlId{"pg"}, "padGrid", "Drums", {}, {}, {}, {}};
    pg.bindings.push_back(model::Binding{
        model::BindingId{"b2"}, "notes", model::Direction::inout, model::NoteSpec{}, {}});
    demo.pages[0].controls.push_back(pg);
    demo.pages[0].layouts[0].second.placements.emplace_back(pg.id,
                                                            model::Placement{448, 300, 272, 272});
    rig.repo.projects.front() = demo;
    rig.openDemo(Mode::performance);
    const auto press = [&](control_engine::PointerPhase phase, foundation::Point at) {
        control_engine::PointerEvent ev;
        ev.phase = phase;
        ev.position = at;
        ev.controlSize = {384, 144};
        ev.timestamp = rig.clock.now();
        rig.app->pointer(kb.id, ev);
    };
    press(control_engine::PointerPhase::down, {200, 10});  // +
    press(control_engine::PointerPhase::up, {200, 10});
    CHECK(rig.app->live(kb.id).octave == 1);
    control_engine::PointerEvent bank;  // the drum grid's bank + (a bank is 16 notes)
    bank.position = {250, 10};
    bank.controlSize = {272, 272};
    bank.timestamp = rig.clock.now();
    bank.phase = control_engine::PointerPhase::down;
    rig.app->pointer(pg.id, bank);
    bank.phase = control_engine::PointerPhase::up;
    rig.app->pointer(pg.id, bank);
    CHECK(rig.app->live(pg.id).octave == 1);
    press(control_engine::PointerPhase::down, {10, 130});  // the lowest key, now C4
    CHECK(rig.lastSent() == std::vector<std::uint8_t>{0x90, 0x48, 0x7F});
    press(control_engine::PointerPhase::up, {10, 130});
    rig.app->frame();
    rig.clock.advance(2s);
    rig.app->frame();
    CHECK(rig.runtimeState.states[demo.id.value()].octaves.at("kb") == 1);
    CHECK(rig.runtimeState.states[demo.id.value()].octaves.at("pg") == 1);
    CHECK_FALSE(rig.app->hasUnsavedChanges());
    REQUIRE(rig.app->closeProject().ok());
    CHECK(rig.repo.projects.front() == demo);  // the project file is untouched

    rig.openDemo(Mode::performance);
    CHECK(rig.app->live(kb.id).octave == 1);
    CHECK(rig.app->live(pg.id).octave == 1);
}

TEST_CASE("application: the state is written 2 s after a value change, not before",
          "[unit][application]") {
    Rig rig;
    rig.openDemo(Mode::performance);
    const auto id = rig.app->project().id.value();
    const auto saves = rig.runtimeState.saves;
    rig.deliver({0xB0, 0x4A, 0x7F});
    rig.app->frame();
    rig.clock.advance(1s);
    rig.app->frame();
    CHECK(rig.runtimeState.saves == saves);
    rig.clock.advance(1s);
    rig.app->frame();
    REQUIRE(rig.runtimeState.saves == saves + 1);
    const auto& state = rig.runtimeState.states[id];
    CHECK(state.values.at("knob-1").at("value") == 1.0);
    CHECK(state.currentPage == "page-1");
    CHECK_FALSE(state.values.contains("drumPad-1"));
    rig.clock.advance(5s);
    rig.app->frame();
    CHECK(rig.runtimeState.saves == saves + 1);  // nothing new
}

TEST_CASE("application: the state is written on page switch, close and suspend",
          "[unit][application]") {
    Rig rig;
    REQUIRE(rig.app->listProjects().ok());
    auto demo = rig.repo.projects.front();
    demo.pages.push_back(model::Page{model::PageId{"page-2"}, "Page 2", {}, {}, {}});
    REQUIRE(rig.app->openProjectFromMemory(demo, Mode::performance).ok());
    const auto saves = rig.runtimeState.saves;
    rig.app->setCurrentPage(1);
    CHECK(rig.runtimeState.saves == saves + 1);
    CHECK(rig.runtimeState.states[demo.id.value()].currentPage == "page-2");
    rig.app->suspend();
    CHECK(rig.runtimeState.saves == saves + 2);
    REQUIRE(rig.app->closeProject().ok());
    CHECK(rig.runtimeState.saves == saves + 3);
}

TEST_CASE("application: deleting a project removes its state and endpoint mapping",
          "[unit][application]") {
    Rig rig;
    plug(rig, kSynthIn, routing::Direction::input);
    const auto [id, port] = demoKey(rig);
    rig.openDemo(Mode::edit);
    REQUIRE(rig.app->selectInput(kSynthIn).ok());
    const model::ProjectId projectId{id};
    REQUIRE(rig.app->deleteProject(projectId).ok());
    CHECK_FALSE(rig.runtimeState.states.contains(id));
    CHECK_FALSE(rig.settings.stored.projects.contains(id));
    CHECK(rig.app->mode() == Mode::library);
}

TEST_CASE("application: the network session is applied at start and re-asserted on resume",
          "[unit][application]") {
    Rig rig;
    CHECK(rig.network.enabledCalls.empty());  // off by default: left alone
    rig.settings.stored.networkSessionEnabled = true;
    rig.restart();
    CHECK(rig.network.enabledCalls == std::vector<bool>{true});
    rig.network.current.enabled = false;  // the system dropped it in the background
    rig.app->suspend();
    rig.app->resume();
    CHECK(rig.network.current.enabled);

    int changes = 0;
    const auto connection = rig.app->changed.connect([&] { ++changes; });
    rig.app->setNetworkSessionEnabled(false);
    CHECK_FALSE(rig.network.current.enabled);
    CHECK_FALSE(rig.settings.stored.networkSessionEnabled);
    CHECK(changes > 0);  // network.changed → changed
    CHECK(&rig.app->networkSession() == &rig.network);
}

TEST_CASE("application: the network session stays off on resume when disabled",
          "[unit][application]") {
    Rig rig;
    rig.app->resume();
    CHECK(rig.network.enabledCalls.empty());
}

TEST_CASE("application: after a reconnect the same value is sent again", "[unit][application]") {
    Rig rig;
    const routing::EndpointRef out{"301", "Synth"};
    plug(rig, out, routing::Direction::output);
    rig.openDemo(Mode::performance);
    REQUIRE(rig.app->selectOutput(out).ok());
    rig.deliver({0xB0, 0x4A, 0x40});  // feedback sets the knob to raw 64 and lastRaw to 64
    rig.app->frame();
    // A tiny drag keeps the raw value: nothing is sent.
    const auto drag = [&] {
        using control_engine::PointerPhase;
        rig.app->pointer(kKnob, rig.event(PointerPhase::down, 60, 70));
        rig.app->pointer(kKnob, rig.event(PointerPhase::move, 60, 69.8F));
        rig.app->pointer(kKnob, rig.event(PointerPhase::up, 60, 69.8F));
        rig.app->frame();
    };
    drag();
    REQUIRE(rig.sender.sent.empty());

    rig.directory.remove(out.identifier);
    plug(rig, out, routing::Direction::output);  // reconnect
    rig.clock.advance(1s);                       // not a double-tap (that resets the knob)
    drag();
    REQUIRE_FALSE(rig.sender.sent.empty());
    CHECK(rig.lastSent() == std::vector<std::uint8_t>{0xB0, 0x4A, 0x40});
}

TEST_CASE("application: the virtual ports report open", "[unit][application]") {
    Rig rig;  // opens them
    CHECK(rig.app->virtualPortsOpen());
}

// MIDI_SPEC.md §12.6: with no stored choice, every device is used; a device plugged in later too.
TEST_CASE("application: an unmapped project uses All devices and follows hot-plug",
          "[unit][application]") {
    Rig rig;
    rig.openDemo(Mode::edit);
    CHECK(rig.app->selectedOutput() == routing::allDevices());
    CHECK(rig.app->defaultOutput() == routing::allDevices());
    CHECK(rig.app->outputStatus() == routing::PortStatus::missing);  // nothing plugged yet
    plug(rig, kSynthOut, routing::Direction::output);
    CHECK(rig.app->outputStatus() == routing::PortStatus::connected);
    REQUIRE(rig.sender.opened.size() == 1);
    CHECK(rig.sender.opened[0] == kSynthOut);
    CHECK_FALSE(rig.settings.stored.defaultOutput.has_value());  // nothing written
}

// UX-NOTE-03: one notice per device name, none for the start-up list or the own ports; in
// Performance only the last device event (the capsule text).
TEST_CASE("application: devices raise connected and disconnected notices", "[unit][application]") {
    Rig rig;
    plug(rig, kPadsIn, routing::Direction::input);
    rig.restart();  // Pads is in the start-up list
    while (rig.app->takeNotice()) {
    }
    CHECK_FALSE(rig.app->lastDeviceEvent().has_value());

    plug(rig, kSynthIn, routing::Direction::input);
    plug(rig, kSynthOut, routing::Direction::output);
    rig.directory.add({{"v-9", "MidiSurface"}, routing::Direction::output, true});
    auto n = rig.app->takeNotice();
    REQUIRE(n);
    CHECK(n->code == "deviceConnected");
    CHECK(n->text == "Synth connected");
    CHECK_FALSE(rig.app->takeNotice());  // input and output of Synth: one notice; own: none
    REQUIRE(rig.app->lastDeviceEvent());
    CHECK(rig.app->lastDeviceEvent()->text == "Synth connected");
    CHECK(rig.app->lastDeviceEvent()->time == rig.clock.now());

    rig.openDemo(Mode::performance);
    rig.clock.advance(5s);
    rig.directory.remove("201");
    CHECK_FALSE(rig.app->takeNotice());  // Performance: no toast waits
    CHECK(rig.app->lastDeviceEvent()->text == "Pads disconnected");
    CHECK(rig.app->lastDeviceEvent()->time == rig.clock.now());
}

TEST_CASE("application: activity counts what the selected ports carry", "[unit][application]") {
    Rig rig;
    plug(rig, kSynthIn, routing::Direction::input);
    rig.openDemo(Mode::edit);
    REQUIRE(rig.app->selectInput(kSynthIn).ok());
    CHECK(rig.app->inputActivity() == 0);
    const std::vector<std::uint8_t> cc{0xB0, 1, 2};
    // The newest handle: All devices had opened Synth before the explicit choice reopened it.
    rig.receiver.deliver(
        routing::InputHandle{static_cast<std::uint32_t>(rig.receiver.opened.size())}, cc);
    rig.app->frame();
    CHECK(rig.app->inputActivity() == 1);
    CHECK(rig.app->outputActivity() == 0);
}
