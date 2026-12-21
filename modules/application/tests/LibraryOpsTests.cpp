#include "FakeEndpointDirectory.h"
#include "FakeKeepAwake.h"
#include "FakeNetworkMidiSession.h"
#include "FakeVirtualEndpointHost.h"
#include "InMemoryProjectRepository.h"
#include "InMemoryRuntimeStateStore.h"
#include "InMemorySettingsStore.h"
#include "ManualClock.h"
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
        static_cast<void>(router.openVirtualPorts("MidiSurface"));
        app = std::make_unique<AppFacade>(AppFacade::Deps{
            repo, router, types, behaviors, clock, keepAwake, settings, runtimeState, network});
    }

    void open(Mode target) {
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
    InMemoryProjectRepository repo;
    storage::InMemorySettingsStore settings;
    storage::InMemoryRuntimeStateStore runtimeState;
    FakeNetworkMidiSession network;
    std::unique_ptr<AppFacade> app;
};
std::vector<std::string> names(Rig& rig) {
    std::vector<std::string> out;
    for (const auto& s : rig.app->listProjects().value()) {
        out.push_back(s.name);
    }
    return out;
}

model::ProjectId demoId(Rig& rig) { return rig.app->listProjects().value().front().id; }

}  // namespace

// pending: R2-03 (RenameProjectCommand)
TEST_CASE("library: rename a closed project through load, rename, save",
          "[unit][application][library][.pending]") {
    Rig rig;
    const auto id = demoId(rig);
    REQUIRE(rig.app->renameProject(id, "  Stage  ").ok());
    CHECK(rig.repo.projects.front().meta.name == "Stage");
    CHECK_FALSE(rig.app->renameProject(id, "").ok());
    CHECK_FALSE(rig.app->renameProject(model::ProjectId{"nope"}, "x").ok());
    CHECK(rig.repo.projects.front().meta.name == "Stage");
}

// pending: R2-03 (RenameProjectCommand)
TEST_CASE("library: rename the open project is one undoable edit",
          "[unit][application][library][.pending]") {
    Rig rig;
    rig.open(Mode::edit);
    const auto id = rig.app->project().id;
    REQUIRE(rig.app->renameProject(id, "Live").ok());
    CHECK(rig.app->project().meta.name == "Live");
    CHECK(rig.app->canUndo());
    rig.app->undo();
    CHECK(rig.app->project().meta.name == "Demo");
}

TEST_CASE("library: UX-LIB-07 duplicate names copy, copy 2, copy 3",
          "[unit][application][library]") {
    Rig rig;
    const auto id = demoId(rig);
    rig.settings.stored.projects[id.value()]["main"].input = storage::EndpointRef{"in-1", "In"};
    REQUIRE(rig.runtimeState.save(id, storage::RuntimeState{std::string{"page-1"}, {}}).ok());

    const auto a = rig.app->duplicateProject(id);
    REQUIRE(a.ok());
    CHECK(a.value() != id);
    const auto b = rig.app->duplicateProject(id);
    REQUIRE(b.ok());
    const auto c = rig.app->duplicateProject(a.value());
    REQUIRE(c.ok());
    CHECK(names(rig) ==
          std::vector<std::string>{"Demo", "Demo copy", "Demo copy 2", "Demo copy copy"});

    CHECK(rig.settings.stored.projects.contains(a.value().value()));
    CHECK(rig.settings.stored.projects[a.value().value()]["main"].input->identifier == "in-1");
    CHECK(rig.runtimeState.load(a.value()) == storage::RuntimeState{});  // state is not copied
    CHECK(rig.runtimeState.load(id).currentPage == "page-1");
}

TEST_CASE("library: duplicate of the open project takes its unsaved edits",
          "[unit][application][library]") {
    Rig rig;
    rig.open(Mode::edit);
    const auto id = rig.app->project().id;
    REQUIRE(
        rig.app->execute(editing::RenameControlCommand{model::ControlId{"knob-1"}, "Edited"}).ok());
    const auto copy = rig.app->duplicateProject(id);
    REQUIRE(copy.ok());
    const auto loaded = rig.repo.load(copy.value());
    REQUIRE(loaded.ok());
    CHECK(loaded.value().project.pages.front().controls[1].name == "Edited");
}

TEST_CASE("library: export decodes back equal", "[unit][application][library]") {
    Rig rig;
    const auto id = demoId(rig);
    const auto json = rig.app->exportProject(id);
    REQUIRE(json.ok());
    const auto decoded = storage::ProjectCodec::decode(json.value(), rig.types);
    REQUIRE(decoded.ok());
    CHECK(decoded.value().project == rig.repo.projects.front());
    CHECK_FALSE(rig.app->exportProject(model::ProjectId{"nope"}).ok());
}

TEST_CASE("library: import of a new id adds the project", "[unit][application][library]") {
    Rig rig;
    const auto id = demoId(rig);
    const auto json = rig.app->exportProject(id).value();
    REQUIRE(rig.app->deleteProject(id).ok());
    rig.repo.projects.clear();
    const auto imported = rig.app->importProject(json, ImportMode::refuseExisting);
    REQUIRE(imported.ok());
    CHECK(imported.value().id == id);
    CHECK(rig.repo.projects.size() == 1);
    CHECK_FALSE(rig.app->importProject("{not json", ImportMode::keepBoth).ok());
}

TEST_CASE("library: import of an existing id refuses, keeps both or replaces",
          "[unit][application][library]") {
    Rig rig;
    const auto id = demoId(rig);
    const auto json = rig.app->exportProject(id).value();

    const auto refused = rig.app->importProject(json, ImportMode::refuseExisting);
    REQUIRE_FALSE(refused.ok());
    CHECK(refused.error().code == "app.import.exists");
    CHECK(refused.error().message == "Demo");
    CHECK(rig.repo.projects.size() == 1);

    const auto both = rig.app->importProject(json, ImportMode::keepBoth);
    REQUIRE(both.ok());
    CHECK(both.value().id != id);
    CHECK(names(rig) == std::vector<std::string>{"Demo", "Demo (imported)"});

    rig.repo.projects.front().meta.name = "Changed";
    rig.settings.stored.projects[id.value()]["main"].output = storage::EndpointRef{"out-1", "Out"};
    REQUIRE(rig.runtimeState.save(id, storage::RuntimeState{std::string{"page-1"}, {}}).ok());
    const auto replaced = rig.app->importProject(json, ImportMode::replace);
    REQUIRE(replaced.ok());
    CHECK(replaced.value().id == id);
    CHECK(rig.repo.projects.size() == 2);
    CHECK(rig.repo.projects.front().meta.name == "Demo");
    CHECK(rig.settings.stored.projects.contains(id.value()));     // mapping kept
    CHECK(rig.runtimeState.load(id) == storage::RuntimeState{});  // state removed
}

TEST_CASE("library: replacing the open project is refused", "[unit][application][library]") {
    Rig rig;
    rig.open(Mode::edit);
    const auto json = rig.app->exportProject(rig.app->project().id).value();
    const auto replaced = rig.app->importProject(json, ImportMode::replace);
    REQUIRE_FALSE(replaced.ok());
    CHECK(replaced.error().code == "app.import.open");
}
