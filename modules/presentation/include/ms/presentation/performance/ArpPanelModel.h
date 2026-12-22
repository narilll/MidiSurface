#pragma once

#include "ms/model/Project.h"
#include "ms/presentation/ModelDeps.h"

#include <cstddef>
#include <string>
#include <vector>

namespace ms::presentation {

// The arpeggiator settings panel of a keyboard in Play mode (UI_UX_SPEC.md §7.8): rows of buttons
// for MODE, RATE and OCT and a GATE stepper. Reads the keyboard's props from the project and
// writes them with the inspector's command (autosave, undo and the inspector see them). Pure; the
// view draws `rows()` and `gateText()`. Thread: main.
class ArpPanelModel {
public:
    struct Option {
        std::string label;
        std::string value;  // the prop's text, as the inspector sets it
        bool active = false;
    };
    struct Row {
        std::string title;  // "MODE"
        std::string key;    // the prop, "arpMode"
        std::vector<Option> options;
    };

    static constexpr int kGateStep = 10;

    ArpPanelModel(ModelDeps deps, model::ControlId keyboard);

    [[nodiscard]] const model::ControlId& control() const { return control_; }
    [[nodiscard]] std::vector<Row> rows() const;  // MODE, RATE, OCT
    [[nodiscard]] int gate() const;               // percent
    [[nodiscard]] std::string gateText() const;   // "50 %"
    // False at the ends of 10-100.
    [[nodiscard]] bool canStepGate(int direction) const;

    // The option `option` of row `row`; false when out of range or the project refuses.
    bool choose(std::size_t row, std::size_t option);
    // One 10 % step down (-1) or up (+1), clamped to 10-100.
    bool stepGate(int direction);

private:
    bool set(const std::string& key, const std::string& value);

    ModelDeps deps_;
    model::ControlId control_;
};

}  // namespace ms::presentation
