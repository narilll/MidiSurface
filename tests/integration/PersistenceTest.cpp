// Device settings and runtime state survive a restart: two CompositionRoots over the same data
// directories (DATA_MODEL §9.1, §9.2; REQ-CONN-011, REQ-DATA-024).

#include "ms/app/CompositionRoot.h"
#include "ms/application/AppPaths.h"
#include "ms/foundation/SteadyClock.h"
#include "ms/model/Operations.h"
#include "ms/registry/ControlTypeRegistry.h"
#include "ms/storage/FileProjectRepository.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <juce_events/juce_events.h>

#include <algorithm>
#include <filesystem>
#include <memory>
#include <random>
#include <string>

using namespace ms;

namespace {

class DirPaths final : public application::AppPaths {
public:
    explicit DirPaths(std::filesystem::path root) : root_(std::move(root)) {
        for (const auto* name : {"Projects", "State", "Settings", "Logs"}) {
            std::filesystem::create_directories(root_ / name);
        }
    }
    [[nodiscard]] std::filesystem::path projectsDirectory() const override {
        return root_ / "Projects";
    }
    [[nodiscard]] std::filesystem::path stateDirectory() const override { return root_ / "State"; }
    [[nodiscard]] std::filesystem::path settingsDirectory() const override {
        return root_ / "Settings";
    }
    [[nodiscard]] std::filesystem::path logsDirectory() const override { return root_ / "Logs"; }

private:
    std::filesystem::path root_;
};

// Drags the MIDI Mixer project's first knob up.
void raiseKnob(application::AppFacade& facade, const model::ControlId& knob) {
    const foundation::SteadyClock clock;
    control_engine::PointerEvent e;
    e.pointerId = 1;
    e.controlSize = {120, 140};
    e.position = {60, 100};
    e.timestamp = clock.now();
    e.phase = control_engine::PointerPhase::down;
    facade.pointer(knob, e);
    e.position.y = 20;
    e.phase = control_engine::PointerPhase::move;
    facade.pointer(knob, e);
    e.phase = control_engine::PointerPhase::up;
    facade.pointer(knob, e);
    facade.frame();
}

}  // namespace

TEST_CASE("endpoint mapping and values survive a second CompositionRoot", "[integration]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    // Unique per run: concurrent test processes (other builds, other worktrees) share the temp
    // directory, and a fixed name let one run delete another's projects mid-test.
    const auto dir = std::filesystem::temp_directory_path() /
                     ("ms-persistence-test-" + std::to_string(std::random_device{}()));
    std::filesystem::remove_all(dir);
    const model::ControlId knob{"knob-1-a"};
    // Not present on this machine: the selection is kept as a missing endpoint.
    const routing::EndpointRef in{"ms-test-input", "Test Input"};
    const routing::EndpointRef out{"ms-test-output", "Test Output"};
    model::ProjectId id;
    double value = 0;
    {
        app::CompositionRoot root(std::make_unique<DirPaths>(dir));
        auto& facade = root.facade();
        const auto listed = facade.listProjects();  // seeds "MIDI Mixer"
        REQUIRE(listed.ok());
        REQUIRE_FALSE(listed.value().empty());
        id = std::find_if(listed.value().begin(), listed.value().end(), [](const auto& p) {
                 return p.name == "MIDI Mixer";
             })->id;
        REQUIRE(facade.openProject(id, application::Mode::performance).ok());
        REQUIRE(facade.selectInput(in).ok());
        REQUIRE(facade.selectOutput(out).ok());
        raiseKnob(facade, knob);
        value = facade.live(knob).positions[0];
        REQUIRE(value > 0.0);
        root.closeProject();
    }
    {
        app::CompositionRoot root(std::make_unique<DirPaths>(dir));
        auto& facade = root.facade();
        REQUIRE(facade.openProject(id, application::Mode::performance).ok());
        CHECK(facade.selectedInput() == in);
        CHECK(facade.selectedOutput() == out);
        CHECK(facade.live(knob).positions[0] == Catch::Approx(value));
        root.closeProject();
    }
    std::filesystem::remove_all(dir);
}

#ifdef __APPLE__
// The library sync of the AUv3 mode: with an exchange root, the launch pass merges the exchange
// folder into the library before the first view lists it, and suspend() runs a pass too.
TEST_CASE("an exchange root turns on the library sync at launch and in suspend", "[integration]") {
    const juce::ScopedJuceInitialiser_GUI juce;
    const auto dir = std::filesystem::temp_directory_path() /
                     ("ms-libsync-test-" + std::to_string(std::random_device{}()));
    const auto group = dir / "group";
    const registry::ControlTypeRegistry types;
    std::filesystem::create_directories(group / "Exchange" / "Projects");
    storage::FileProjectRepository exchange(group / "Exchange" / "Projects", types);
    auto fromAum = model::newProject("Made in AUM");
    REQUIRE(exchange.save(fromAum).ok());

    {
        app::CompositionRoot root(std::make_unique<DirPaths>(dir / "app"), group);
        const auto file = dir / "app" / "Projects" / (fromAum.id.value() + ".midisurface");
        CHECK(std::filesystem::exists(file));  // merged at launch
        CHECK(std::filesystem::exists(dir / "app" / "State" / "exchange-ledger.json"));

        auto later = model::newProject("Later in AUM");
        REQUIRE(exchange.save(later).ok());
        root.suspend();
        CHECK(std::filesystem::exists(dir / "app" / "Projects" /
                                      (later.id.value() + ".midisurface")));
        root.closeProject();
    }
    {  // without an exchange root nothing is created
        const auto plain = dir / "plain";
        app::CompositionRoot root(std::make_unique<DirPaths>(plain));
        root.suspend();
        CHECK_FALSE(std::filesystem::exists(plain / "State" / "exchange-ledger.json"));
        root.closeProject();
    }
    std::filesystem::remove_all(dir);
}
#endif
