#pragma once

// Shared by the performance and library tests: a real AppFacade over in-memory ports.

#include "InMemoryRuntimeStateStore.h"
#include "InMemorySettingsStore.h"
#include "ManualClock.h"

#include "ms/application/AppFacade.h"
#include "ms/application/NetworkMidiSession.h"
#include "ms/controls/BuiltinControls.h"
#include "ms/design/Theme.h"
#include "ms/presentation/ModelDeps.h"
#include "ms/presentation/paint/Painters.h"
#include "ms/routing/MidiPorts.h"
#include "ms/routing/Router.h"

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace ms::presentation::testing {

class MemoryRepository final : public storage::ProjectRepository {
public:
    std::map<std::string, model::Project> projects;
    bool failSave = false;
    std::vector<foundation::ValidationIssue> warnings;  // returned by every load

    foundation::Result<std::vector<storage::ProjectSummary>> list() override {
        std::vector<storage::ProjectSummary> out;
        out.reserve(projects.size());
        for (const auto& [id, p] : projects) {
            out.push_back({p.id, p.meta.name, p.meta.modifiedAt});
        }
        return out;
    }
    foundation::Result<storage::LoadedProject> load(model::ProjectId id) override {
        const auto it = projects.find(id.value());
        if (it == projects.end()) {
            return foundation::Error{
                foundation::ErrorCategory::io, "test.missing", "missing", "", {}};
        }
        return storage::LoadedProject{it->second, warnings};
    }
    foundation::Result<void> save(const model::Project& project) override {
        if (failSave) {
            return foundation::Error{
                foundation::ErrorCategory::io, "test.save_failed", "disk full", "", {}};
        }
        projects[project.id.value()] = project;
        return {};
    }
    foundation::Result<void> remove(model::ProjectId id) override {
        projects.erase(id.value());
        return {};
    }
};

class NoKeepAwake final : public application::KeepAwake {
public:
    void setKeepAwake(bool /*on*/) override {}
};

class NoPorts final : public routing::EndpointDirectory,
                      public routing::MidiSender,
                      public routing::MidiReceiver,
                      public routing::VirtualEndpointHost {
public:
    std::vector<routing::EndpointInfo> list() const override { return listed; }
    void setListener(routing::EndpointListener* l) override { listener = l; }
    // A device appears (hot-plug).
    void plug(routing::EndpointInfo e) {
        listed.push_back(std::move(e));
        if (listener != nullptr) {
            listener->endpointsChanged();
        }
    }
    std::vector<routing::EndpointInfo> listed;
    routing::EndpointListener* listener = nullptr;
    foundation::Result<routing::OutputHandle>
    open(const routing::EndpointRef& /*unused*/) override {
        return routing::OutputHandle{1};
    }
    void close(routing::OutputHandle /*unused*/) noexcept override {}
    routing::SendStatus send(routing::OutputHandle /*unused*/,
                             std::span<const std::uint8_t> /*unused*/) noexcept override {
        return routing::SendStatus::ok;
    }
    foundation::Result<routing::InputHandle> open(const routing::EndpointRef& /*unused*/,
                                                  routing::RawMidiHandler& /*unused*/) override {
        return routing::InputHandle{1};
    }
    void close(routing::InputHandle /*unused*/) noexcept override {}
    foundation::Result<routing::OutputHandle> createSource(std::string_view /*name*/) override {
        return routing::OutputHandle{2};
    }
    foundation::Result<routing::InputHandle>
    createDestination(std::string_view /*name*/, routing::RawMidiHandler& /*unused*/) override {
        return routing::InputHandle{2};
    }
};

inline model::Control makeControl(const std::string& id, std::string type) {
    model::Control c;
    c.id = model::ControlId{id};
    c.type = std::move(type);
    c.name = id;
    return c;
}

// Page "Main" 400x300 canvas: knob "k1" at (20,20,100,100), fader "f1" at (200,20,60,200).
inline model::Project makeProject(std::string id, std::string name, std::size_t pages = 1) {
    model::Project p;
    p.id = model::ProjectId{std::move(id)};
    p.meta.name = std::move(name);
    p.ports = {{model::LogicalPortId{"main"}, "Main"}};
    p.defaults.port = model::LogicalPortId{"main"};
    p.layoutVariants.push_back(
        {model::LayoutVariantId{"v1"}, "Default", 400, 300, model::FitMode::contain, {}});
    for (std::size_t i = 0; i < pages; ++i) {
        model::Page page;
        page.id = model::PageId{"p" + std::to_string(i)};
        page.name = "Page " + std::to_string(i + 1);
        page.controls.push_back(makeControl("k" + std::to_string(i), "knob"));
        page.controls.push_back(makeControl("f" + std::to_string(i), "fader"));
        page.layouts.push_back({model::LayoutVariantId{"v1"},
                                {{{page.controls[0].id, {20, 20, 100, 100}},
                                  {page.controls[1].id, {200, 20, 60, 200}}}}});
        p.pages.push_back(std::move(page));
    }
    return p;
}

struct Registries {
    registry::ControlTypeRegistry types;
    control_engine::BehaviorRegistry behaviors;
    Registries() { controls::registerBuiltinControls(types, behaviors); }
};

struct Fixture : Registries {
    foundation::ManualClock clock;
    design::ResolvedTheme theme = design::builtinDark();
    PainterRegistry painters;
    MemoryRepository repository;
    NoKeepAwake keepAwake;
    application::NoHaptics haptics;
    storage::InMemorySettingsStore settings;
    storage::InMemoryRuntimeStateStore runtimeState;
    application::UnavailableNetworkMidiSession network;
    NoPorts ports;
    routing::Router router{ports, ports, ports, ports};
    application::AppFacade facade;

    Fixture()
        : facade{{repository, router, types, behaviors, clock, keepAwake, settings, runtimeState,
                  network, haptics}} {
        registerBuiltinPainters(painters);
    }

    ModelDeps deps() { return {facade, types, theme, painters, clock}; }
};

}  // namespace ms::presentation::testing
