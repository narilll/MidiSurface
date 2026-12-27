#include "FacadeImpl.h"

#include "ms/application/Scenes.h"
#include "ms/editing/Commands.h"
#include "ms/model/Operations.h"

#include <algorithm>
#include <functional>
#include <string>
#include <utility>

namespace ms::application {

std::string sceneId(int slot) { return "preset-" + std::to_string(slot); }

char sceneLetter(int slot) { return static_cast<char>('A' + slot - 1); }

const model::Preset* findScene(const model::Project& project, int slot) {
    const auto id = sceneId(slot);
    const auto it = std::find_if(project.presets.begin(), project.presets.end(),
                                 [&](const model::Preset& p) { return p.id == id; });
    return it == project.presets.end() ? nullptr : &*it;
}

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

namespace {

std::string stringProp(const model::Control* c, const char* key) {
    const auto* v = c != nullptr ? c->props.find(key) : nullptr;
    const auto* s = v != nullptr ? std::get_if<std::string>(v) : nullptr;
    return s != nullptr ? *s : std::string{};
}

// The selected scene of the first sceneMorph that has one ("" = none); recursive over groups.
std::string selectedScene(const std::vector<model::Control>& controls) {
    for (const auto& c : controls) {
        auto id = c.type == "sceneMorph" ? stringProp(&c, "selected") : std::string{};
        if (id.empty()) {
            id = selectedScene(c.children);
        }
        if (!id.empty()) {
            return id;
        }
    }
    return {};
}

}  // namespace

bool AppFacade::sceneSet(const model::ControlId& control, const char* key, const std::string& id,
                         std::optional<editing::CoalesceKey> coalesce) {
    const auto path = model::findControl(project(), control);
    if (stringProp(path ? model::controlAt(project(), *path) : nullptr, key) == id) {
        return true;  // already there: no no-op undo step
    }
    return execute(editing::SetPropertyCommand{control, key, id}, coalesce).ok();
}

bool AppFacade::sceneTap(const model::ControlId& control, int slot) {
    if (mode() != Mode::performance || slot < 1) {
        return false;
    }
    const auto id = sceneId(slot);
    const auto path = model::findControl(project(), control);
    if (stringProp(path ? model::controlAt(project(), *path) : nullptr, "selected") == id) {
        return sceneSet(control, "selected", "");  // tap the selected slot: deselect
    }
    // One key for both steps of a select-empty tap: one undo step, never a ring on a missing scene.
    const auto key = std::hash<std::string>{}("scene-tap:" + id);
    if (const auto* scene = findScene(project(), slot)) {
        impl_->engine.recall(scene->values);
    } else if (!execute(editing::StorePresetCommand{id,
                                                    "Scene " + std::string(1, sceneLetter(slot)),
                                                    impl_->engine.snapshot()},
                        key)
                    .ok()) {
        return false;
    }
    return sceneSet(control, "selected", id, key);
}

bool AppFacade::sceneAssign(const model::ControlId& control, bool right, int slot) {
    return mode() == Mode::performance && slot >= 1 &&
           sceneSet(control, right ? "sceneB" : "sceneA", sceneId(slot));
}

bool AppFacade::sceneDelete(const model::ControlId& control, int slot) {
    const auto key = std::hash<std::string>{}("scene-clear:" + sceneId(slot));  // one undo step
    if (mode() != Mode::performance || findScene(project(), slot) == nullptr ||
        !execute(editing::DeletePresetCommand{sceneId(slot)}, key).ok()) {
        return false;
    }
    const auto path = model::findControl(project(), control);
    if (stringProp(path ? model::controlAt(project(), *path) : nullptr, "selected") ==
        sceneId(slot)) {
        return sceneSet(control, "selected", "", key);
    }
    return true;
}

void AppFacade::sceneAutoSave(const model::ControlId& control) {
    if (mode() != Mode::performance || !impl_->history) {
        return;
    }
    std::string id;
    for (const auto& page : project().pages) {
        if (id = selectedScene(page.controls); !id.empty()) {
            break;
        }
    }
    const auto scene = std::find_if(project().presets.begin(), project().presets.end(),
                                    [&](const model::Preset& p) { return p.id == id; });
    if (id.empty() || scene == project().presets.end()) {
        return;
    }
    auto values = scene->values;
    for (auto& entry : impl_->engine.snapshot()) {  // what a snapshot keeps of this control
        if (entry.control != control) {
            continue;
        }
        const auto at = std::find_if(values.begin(), values.end(),
                                     [&](const auto& e) { return e.control == control; });
        if (at != values.end()) {
            *at = std::move(entry);
        } else {
            values.push_back(std::move(entry));
        }
    }
    if (values == scene->values) {
        return;
    }
    // ponytail: a full execute (validate, compile, publish) per wheel step, about 1.6 ms on the
    // Live Set in Debug; save once per frame or after the wheel goes idle if trackpad rates hurt.
    // One undo step per run of saves into the same scene (DocumentHistory coalescing).
    static_cast<void>(execute(editing::StorePresetCommand{id, scene->name, std::move(values)},
                              std::hash<std::string>{}("scene-save:" + id)));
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
