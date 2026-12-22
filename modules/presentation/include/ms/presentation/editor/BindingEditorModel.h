#pragma once

#include "ms/application/AppFacade.h"
#include "ms/foundation/Result.h"
#include "ms/model/Project.h"
#include "ms/registry/ControlTypeRegistry.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ms::presentation {

// Binding list of the selected control: add, change, remove (WP-10). Every operation: Thread: main.
class BindingEditorModel {
public:
    // Everything referenced outlives the model.
    // `hosted`: no Connections to offer, so a missing input reads "Waiting for MIDI…".
    BindingEditorModel(application::AppFacade& facade, const registry::ControlTypeRegistry& types,
                       bool hosted = false);
    ~BindingEditorModel();
    BindingEditorModel(const BindingEditorModel&) = delete;
    BindingEditorModel& operator=(const BindingEditorModel&) = delete;
    BindingEditorModel(BindingEditorModel&&) = delete;
    BindingEditorModel& operator=(BindingEditorModel&&) = delete;

    void setSelection(std::optional<model::ControlId> control);

    struct Row {
        std::string source;  // value channel name
        model::Direction direction = model::Direction::out;
        std::string type;  // "note", "cc", "programChange", "pitchBend", "channelPressure"
        int channel = 0;   // 1-16; 0 = project default
        int number = -1;   // note, controller or fixed program; -1 = none
        int rangeMin = 0;
        int rangeMax = 127;
        // The keyboard binding form (keyboard, padGrid): no number; rangeMax is the velocity.
        bool notes = false;
        friend bool operator==(const Row&, const Row&) = default;
    };
    [[nodiscard]] std::vector<Row> rows() const;
    [[nodiscard]] std::vector<std::string> sources() const;  // the type's channel names
    [[nodiscard]] foundation::Result<void> add();
    [[nodiscard]] foundation::Result<void> update(std::size_t index, const Row& row);
    [[nodiscard]] foundation::Result<void> remove(std::size_t index);

    // MIDI learn (UX-LEARN-01..05, R2-06); a selection change cancels.
    struct LearnView {
        bool armed = false;
        std::optional<std::size_t> row;  // armed row; nullopt: a new binding
        std::string text;                // "Waiting for MIDI…", "No MIDI input connected", ...
        friend bool operator==(const LearnView&, const LearnView&) = default;
    };
    [[nodiscard]] foundation::Result<void> learn(std::optional<std::size_t> row);  // nullopt: new
    void cancelLearn();
    [[nodiscard]] LearnView learnView() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::presentation
