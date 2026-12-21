#include "FakeKeepAwake.h"
#include "InMemoryProjectRepository.h"
#include "ManualClock.h"

#include "ms/application/AppFacade.h"
#include "ms/controls/BuiltinControls.h"
#include "ms/editing/Commands.h"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

using namespace ms;
using namespace ms::application;
using namespace std::chrono_literals;

namespace {

// ponytail: the four routing ports in one local fake until WP-01b's shared routing doubles are on
// stage-0; swap to RecordingMidiSender and FakeVirtualEndpointHost then.
class LoopbackPorts final : public routing::EndpointDirectory,
                            public routing::MidiSender,
                            public routing::MidiReceiver,
                            public routing::VirtualEndpointHost {
public:
    [[nodiscard]] std::vector<routing::EndpointInfo> list() const override { return {}; }
    void setListener(routing::EndpointListener* /*listener*/) override {}

    [[nodiscard]] foundation::Result<routing::OutputHandle>
    open(const routing::EndpointRef& /*endpoint*/) override {
        return routing::OutputHandle{1};
    }
    void close(routing::OutputHandle /*handle*/) noexcept override {}
    [[nodiscard]] routing::SendStatus send(routing::OutputHandle /*handle*/,
                                           std::span<const std::uint8_t> bytes) noexcept override {
        sent.emplace_back(bytes.begin(), bytes.end());
        return routing::SendStatus::ok;
    }

    [[nodiscard]] foundation::Result<routing::InputHandle>
    open(const routing::EndpointRef& /*endpoint*/, routing::RawMidiHandler& handler) override {
        input_ = &handler;
        return routing::InputHandle{1};
    }
    void close(routing::InputHandle /*handle*/) noexcept override {}

    [[nodiscard]] foundation::Result<routing::OutputHandle>
    createSource(std::string_view /*name*/) override {
        return routing::OutputHandle{100};
    }
    [[nodiscard]] foundation::Result<routing::InputHandle>
    createDestination(std::string_view /*name*/, routing::RawMidiHandler& handler) override {
        destination_ = &handler;
        return routing::InputHandle{100};
    }

    // A client sends to the app's virtual destination.
    void deliver(std::vector<std::uint8_t> bytes) {
        REQUIRE(destination_ != nullptr);
        destination_->bytesReceived(bytes, foundation::TimePoint{});
    }

    std::vector<std::vector<std::uint8_t>> sent;

private:
    routing::RawMidiHandler* input_ = nullptr;
    routing::RawMidiHandler* destination_ = nullptr;
};

struct Rig {
    Rig() {
        controls::registerBuiltinControls(types, behaviors);
        static_cast<void>(router.openVirtualPorts("MidiSurface"));
        app = std::make_unique<AppFacade>(
            AppFacade::Deps{repo, router, types, behaviors, clock, keepAwake});
    }

    // Seeds the library and opens the demo.
    void openDemo(Mode target) {
        const auto listed = app->listProjects();
        REQUIRE(listed.ok());
        REQUIRE(listed.value().size() == 1);
        const auto opened = app->openProject(listed.value().front().id, target);
        INFO((opened.ok() ? std::string{} : opened.error().code));
        REQUIRE(opened.ok());
    }

    control_engine::PointerEvent event(control_engine::PointerPhase phase, float x, float y) {
        control_engine::PointerEvent e;
        e.pointerId = 1;
        e.phase = phase;
        e.position = {x, y};
        e.controlSize = {120, 140};
        e.timestamp = clock.now();
        return e;
    }

    LoopbackPorts ports;
    routing::Router router{ports, ports, ports, ports};
    registry::ControlTypeRegistry types;
    control_engine::BehaviorRegistry behaviors;
    foundation::ManualClock clock;
    FakeKeepAwake keepAwake;
    InMemoryProjectRepository repo;
    std::unique_ptr<AppFacade> app;
};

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

TEST_CASE("application: the demo is seeded once, into an empty library only",
          "[unit][application]") {
    Rig rig;
    const auto first = rig.app->listProjects();
    REQUIRE(first.ok());
    REQUIRE(first.value().size() == 1);
    CHECK(first.value().front().name == "Demo");
    REQUIRE(rig.repo.projects.size() == 1);
    const auto& page = rig.repo.projects.front().pages.front();
    CHECK(page.controls.size() == 9);
    CHECK(page.layouts.front().second.placements.size() == 9);

    rig.repo.projects.clear();
    const auto second = rig.app->listProjects();
    REQUIRE(second.ok());
    CHECK(second.value().empty());
}

TEST_CASE("application: a library that is not empty gets no demo", "[unit][application]") {
    Rig rig;
    model::Project mine;
    mine.id = model::ProjectId{"mine"};
    mine.meta.name = "Mine";
    rig.repo.projects.push_back(mine);
    const auto listed = rig.app->listProjects();
    REQUIRE(listed.ok());
    REQUIRE(listed.value().size() == 1);
    CHECK(listed.value().front().name == "Mine");
}

TEST_CASE("application: opening the demo compiles it and sets the mode",
          "[.pending][needs:WP-03][needs:WP-04][needs:WP-05]") {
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
          "[.pending][needs:WP-03][needs:WP-04][needs:WP-05]") {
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
    rig.app->closeProject();
    CHECK(rig.app->mode() == Mode::library);
    CHECK_FALSE(rig.keepAwake.on);
}

TEST_CASE("application: a drag on the demo knob sends CC 74",
          "[.pending][needs:WP-01b][needs:WP-03][needs:WP-04][needs:WP-05]") {
    Rig rig;
    rig.openDemo(Mode::performance);
    using control_engine::PointerPhase;
    rig.app->pointer(kKnob, rig.event(PointerPhase::down, 60, 70));
    rig.app->pointer(kKnob, rig.event(PointerPhase::move, 60, 10));
    rig.app->pointer(kKnob, rig.event(PointerPhase::up, 60, 10));
    rig.app->frame();
    REQUIRE_FALSE(rig.ports.sent.empty());
    const auto& bytes = rig.ports.sent.back();
    REQUIRE(bytes.size() == 3);
    CHECK(bytes[0] == 0xB0);
    CHECK(bytes[1] == 0x4A);
    CHECK(rig.app->live(kKnob).positions[0] > 0.0);
}

TEST_CASE("application: inbound CC 74 sets the knob and sends nothing back",
          "[.pending][needs:WP-01b][needs:WP-03][needs:WP-04][needs:WP-05]") {
    Rig rig;
    rig.openDemo(Mode::performance);
    rig.ports.deliver({0xB0, 0x4A, 0x7F});
    rig.app->frame();
    CHECK(rig.app->live(kKnob).positions[0] == 1.0);
    rig.ports.deliver({0xB0, 0x4A, 0x00});
    rig.app->frame();
    CHECK(rig.app->live(kKnob).positions[0] == 0.0);
    CHECK(rig.ports.sent.empty());
}

TEST_CASE("application: an edit is autosaved 2 s after it, not before",
          "[.pending][needs:WP-03][needs:WP-04][needs:WP-05]") {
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

TEST_CASE("application: undo restores the document and redo reapplies it",
          "[.pending][needs:WP-03][needs:WP-04][needs:WP-05]") {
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
          "[.pending][needs:WP-01b][needs:WP-03][needs:WP-04][needs:WP-05]") {
    Rig rig;
    rig.openDemo(Mode::edit);
    rig.ports.deliver({0xB0, 0x4A, 0x7F});
    rig.app->frame();
    REQUIRE(rig.app->live(kKnob).positions[0] == 1.0);
    REQUIRE(rig.app->execute(editing::RenameControlCommand{kKnob, "Renamed"}).ok());
    CHECK(rig.app->live(kKnob).positions[0] == 1.0);
}

TEST_CASE("application: a page switch releases held pads",
          "[.pending][needs:WP-01b][needs:WP-03][needs:WP-04][needs:WP-05]") {
    Rig rig;
    REQUIRE(rig.app->listProjects().ok());
    auto demo = rig.repo.projects.front();
    demo.pages.push_back(model::Page{model::PageId{"page-2"}, "Page 2", {}, {}});
    REQUIRE(rig.app->openProjectFromMemory(demo, Mode::performance).ok());
    const model::ControlId pad{"drumPad-1"};
    rig.app->pointer(pad, rig.event(control_engine::PointerPhase::down, 10, 10));
    rig.app->frame();
    REQUIRE_FALSE(rig.ports.sent.empty());
    CHECK(rig.ports.sent.back()[0] == 0x90);
    rig.app->setCurrentPage(1);
    CHECK(rig.app->currentPage() == 1);
    const auto& off = rig.ports.sent.back();
    CHECK(off[1] == 36);
    CHECK((off[0] == 0x80 || (off[0] == 0x90 && off[2] == 0)));
}

TEST_CASE("application: a failed save leaves an error notice and keeps the edit",
          "[.pending][needs:WP-03][needs:WP-04][needs:WP-05]") {
    Rig rig;
    rig.openDemo(Mode::edit);
    REQUIRE(rig.app->execute(editing::RenameControlCommand{kKnob, "Renamed"}).ok());
    rig.repo.failSave = true;
    CHECK_FALSE(rig.app->saveNow());
    const auto notice = rig.app->takeNotice();
    REQUIRE(notice.has_value());
    CHECK(notice->severity == Notice::Severity::error);
    rig.repo.failSave = false;
    rig.app->closeProject();  // still dirty: saves now
    CHECK(rig.repo.projects.front().pages.front().controls[1].name == "Renamed");
    CHECK(rig.app->mode() == Mode::library);
}
