#include "FacadeImpl.h"

#include "ms/application/Scenes.h"
#include "ms/editing/Commands.h"
#include "ms/model/Operations.h"

#include <algorithm>
#include <string>
#include <utility>

namespace ms::application {

std::string sceneId(int slot) { return "preset-" + std::to_string(slot); }

const model::Preset* findScene(const model::Project& project, int slot) {
    const auto id = sceneId(slot);
    const auto it = std::find_if(project.presets.begin(), project.presets.end(),
                                 [&](const model::Preset& p) { return p.id == id; });
    return it == project.presets.end() ? nullptr : &*it;
}

const char* farSceneProp(double crossfader) { return crossfader >= 0.5 ? "sceneA" : "sceneB"; }

std::vector<model::PresetEntry> morphEntries(const model::Preset& a, const model::Preset& b,
                                             double t) {
    std::vector<model::PresetEntry> out;
    // ponytail: O(n^2) lookups per moved frame; index by control if presets grow large.
    for (const auto& ea : a.values) {
        const auto eb = std::find_if(b.values.begin(), b.values.end(),
                                     [&](const auto& e) { return e.control == ea.control; });
        if (eb == b.values.end()) {
            continue;
        }
        model::PresetEntry entry{ea.control, {}};
        for (const auto& [name, va] : ea.values) {
            const auto vb = std::find_if(eb->values.begin(), eb->values.end(),
                                         [&](const auto& v) { return v.first == name; });
            if (vb != eb->values.end()) {
                entry.values.emplace_back(name, va + (vb->second - va) * t);
            }
        }
        if (!entry.values.empty()) {
            out.push_back(std::move(entry));
        }
    }
    return out;
}

bool AppFacade::sceneStore(int slot) {
    if (mode() != Mode::performance || slot < 1) {
        return false;
    }
    const auto id = sceneId(slot);
    const auto* existing = findScene(project(), slot);
    auto name = existing != nullptr ? existing->name : "Scene " + std::to_string(slot);
    const auto ok =
        execute(editing::StorePresetCommand{id, std::move(name), impl_->engine.snapshot()}).ok();
    if (ok && hapticsEnabled()) {
        impl_->deps.haptics.play(control_engine::Feel::toggle);
    }
    return ok;
}

bool AppFacade::sceneDelete(int slot) {
    return mode() == Mode::performance && findScene(project(), slot) != nullptr &&
           execute(editing::DeletePresetCommand{sceneId(slot)}).ok();
}

bool AppFacade::sceneTap(const model::ControlId& control, int slot) {
    if (mode() != Mode::performance) {
        return false;
    }
    if (findScene(project(), slot) == nullptr) {
        return sceneStore(slot);
    }
    const auto position = impl_->engine.live(control).positions[0];
    const auto prop = farSceneProp(position);
    const auto path = model::findControl(project(), control);
    const auto* c = path ? model::controlAt(project(), *path) : nullptr;
    const auto* current = c != nullptr ? c->props.find(prop) : nullptr;
    if (const auto* id = current != nullptr ? std::get_if<std::string>(current) : nullptr;
        id != nullptr && *id == sceneId(slot)) {
        return true;  // already there: no no-op undo step
    }
    return execute(editing::SetPropertyCommand{control, farSceneProp(position), sceneId(slot)})
        .ok();
}

void AppFacade::morph(const model::ControlId& control) {
    const auto path = model::findControl(project(), control);
    const auto* c = path ? model::controlAt(project(), *path) : nullptr;
    const auto* type = c != nullptr ? impl_->deps.types.find(c->type) : nullptr;
    if (type == nullptr || c->type != "sceneMorph") {
        return;
    }
    const auto t = impl_->engine.live(control).positions[0];
    const auto seen = impl_->morphedAt.find(control);
    if (seen == impl_->morphedAt.end()) {
        impl_->morphedAt.emplace(control, t);  // first sight (open, new control): no morph
        return;
    }
    if (seen->second == t) {
        return;
    }
    seen->second = t;
    const auto side = [&](const char* key) -> const model::Preset* {
        const auto id = registry::effectiveString(*type, c->props, key);
        const auto it = std::find_if(project().presets.begin(), project().presets.end(),
                                     [&](const model::Preset& p) { return p.id == id; });
        return it == project().presets.end() ? nullptr : &*it;
    };
    const auto *a = side("sceneA"), *b = side("sceneB");
    if (a == nullptr || b == nullptr || a == b) {
        return;
    }
    const auto entries = morphEntries(*a, *b, t);
    impl_->engine.recall(entries);
}

}  // namespace ms::application
