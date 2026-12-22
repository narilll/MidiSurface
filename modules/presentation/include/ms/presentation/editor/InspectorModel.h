#pragma once

#include "ms/application/AppFacade.h"
#include "ms/design/Theme.h"
#include "ms/foundation/Result.h"
#include "ms/model/Project.h"
#include "ms/registry/ControlTypeRegistry.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ms::presentation {

// Inspector of the selection (WP-10, R2-06): none → project fields ("project.name", "grid.size",
// "grid.snap", "fit"), one control → its fields, several → no fields. Every operation: Thread:
// main.
class InspectorModel {
public:
    // Everything referenced outlives the model.
    InspectorModel(application::AppFacade& facade, const registry::ControlTypeRegistry& types,
                   const design::ResolvedTheme& theme);
    ~InspectorModel();
    InspectorModel(const InspectorModel&) = delete;
    InspectorModel& operator=(const InspectorModel&) = delete;
    InspectorModel(InspectorModel&&) = delete;
    InspectorModel& operator=(InspectorModel&&) = delete;

    void setSelection(std::optional<model::ControlId> control);  // as the vector overload
    void setSelection(const std::vector<model::ControlId>& controls);
    [[nodiscard]] std::string title() const;  // e.g. "Project", the control's name, "3 controls"

    struct Field {
        enum class Kind : std::uint8_t { text, number, integer, toggle, choice };
        std::string key;  // "name", "x", "y", "width", "height", a property key, "style.color"
        std::string label;
        Kind kind = Kind::text;
        std::string value;                        // as text; toggle: "true"/"false"
        std::vector<std::string> choices;         // choice only: the ids (what `set` takes)
        std::vector<std::string> choiceLabels{};  // choice only: shown; empty: the ids
        friend bool operator==(const Field&, const Field&) = default;
    };
    [[nodiscard]] std::vector<Field> fields() const;  // empty without a selection
    // Parses `value` for the field's kind and executes the matching command.
    [[nodiscard]] foundation::Result<void> set(std::string_view key, std::string_view value);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::presentation
