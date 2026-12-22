#include "ms/presentation/performance/ArpPanelModel.h"

#include "ms/model/Operations.h"
#include "ms/presentation/editor/EditorRules.h"
#include "ms/registry/ControlTypeRegistry.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>

namespace ms::presentation {

namespace {

constexpr int kGateMin = 10;
constexpr int kGateMax = 100;

const model::Control* find(const model::Project& project, const model::ControlId& id) {
    const auto path = model::findControl(project, id);
    return path ? model::controlAt(project, *path) : nullptr;
}

// MODE reads short in a row of five buttons.
std::string modeLabel(const std::string& value, const std::string& label) {
    if (value == "upDown") {
        return "Up-Dn";
    }
    return value == "asPlayed" ? "Played" : label;
}

}  // namespace

ArpPanelPlacement placeArpPanel(foundation::Rect anchor, float width, float height,
                                float compactHeight, foundation::Rect view, float stripBottom) {
    const float w = std::min(width, view.width);
    const float x = std::clamp(anchor.right() - w, view.x, view.right() - w);
    const float top = std::max(view.y, stripBottom);
    const float below = view.bottom() - anchor.bottom();
    const float above = anchor.y - top;
    const auto at = [&](float y, float h, bool compact) {
        return ArpPanelPlacement{{x, y, w, h}, compact};
    };
    if (height <= below) {
        return at(anchor.bottom(), height, false);
    }
    if (compactHeight <= below) {
        return at(anchor.bottom(), compactHeight, true);
    }
    if (height <= above) {
        return at(anchor.y - height, height, false);
    }
    if (compactHeight <= above) {
        return at(anchor.y - compactHeight, compactHeight, true);
    }
    return at(std::max(top, view.bottom() - compactHeight), compactHeight, true);
}

ArpPanelModel::ArpPanelModel(ModelDeps deps, model::ControlId keyboard)
    : deps_(deps), control_(std::move(keyboard)) {
    if (deps_.facade.mode() != application::Mode::library) {
        project_ = deps_.facade.project().id;
    }
}

bool ArpPanelModel::exists() const {
    if (deps_.facade.mode() == application::Mode::library ||
        deps_.facade.project().id != project_) {
        return false;
    }
    const auto* c = find(deps_.facade.project(), control_);
    return c != nullptr && c->type == "keyboard";
}

std::vector<ArpPanelModel::Row> ArpPanelModel::rows() const {
    std::vector<Row> out;
    if (!exists()) {
        return out;
    }
    const auto& project = deps_.facade.project();
    const auto* control = find(project, control_);
    const auto* type = control != nullptr ? deps_.types.find(control->type) : nullptr;
    if (type == nullptr) {
        return out;
    }
    const auto row = [&](const char* title, const char* key, bool shortModes) {
        const auto* d = registry::descriptor(*type, key);
        if (d == nullptr) {
            return;
        }
        const auto current = registry::effectiveString(*type, control->props, key);
        Row r{title, key, {}};
        for (std::size_t i = 0; i < d->allowedValues.size(); ++i) {
            const auto& value = d->allowedValues[i];
            auto label = i < d->allowedLabels.size() ? d->allowedLabels[i] : value;
            r.options.push_back(
                {shortModes ? modeLabel(value, label) : std::move(label), value, value == current});
        }
        if (std::string_view{key} == "arpRate") {
            std::reverse(r.options.begin(), r.options.end());  // fastest first, as the panel reads
        }
        out.push_back(std::move(r));
    };
    row("MODE", "arpMode", true);
    row("RATE", "arpRate", false);
    Row oct{"OCT", "arpOctaves", {}};
    const auto octaves =
        static_cast<int>(registry::effectiveNumber(*type, control->props, "arpOctaves"));
    for (int n = 1; n <= 4; ++n) {
        oct.options.push_back({std::to_string(n), std::to_string(n), n == octaves});
    }
    out.push_back(std::move(oct));
    return out;
}

int ArpPanelModel::gate() const {
    if (!exists()) {
        return 50;
    }
    const auto* c = find(deps_.facade.project(), control_);
    const auto* type = c != nullptr ? deps_.types.find(c->type) : nullptr;
    return type == nullptr
               ? 50
               : std::clamp(static_cast<int>(registry::effectiveNumber(*type, c->props, "arpGate")),
                            kGateMin, kGateMax);
}

std::string ArpPanelModel::gateText() const { return std::to_string(gate()) + " %"; }

bool ArpPanelModel::canStepGate(int direction) const {
    const int g = gate();
    return direction < 0 ? g > kGateMin : g < kGateMax;
}

bool ArpPanelModel::set(const std::string& key, const std::string& value) {
    if (!exists()) {
        return false;
    }
    auto command =
        editor::inspectorCommand(deps_.facade.project(), control_, deps_.types, key, value);
    return command.ok() && deps_.facade.execute(*command.value()).ok();
}

bool ArpPanelModel::choose(std::size_t row, std::size_t option) {
    const auto all = rows();
    if (row >= all.size() || option >= all[row].options.size()) {
        return false;
    }
    return set(all[row].key, all[row].options[option].value);
}

bool ArpPanelModel::stepGate(int direction) {
    if (!canStepGate(direction)) {
        return false;
    }
    const int next =
        std::clamp(gate() + (direction < 0 ? -kGateStep : kGateStep), kGateMin, kGateMax);
    return set("arpGate", std::to_string(next));
}

}  // namespace ms::presentation
