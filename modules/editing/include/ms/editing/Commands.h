#pragma once

#include "ms/editing/EditCommand.h"
#include "ms/foundation/Result.h"
#include "ms/model/Project.h"
#include "ms/registry/ControlTypeRegistry.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ms::editing {

// The edit commands of the fast track (WP-03). An unknown page or control: Error{validation}.
// Thread: main.

// Adds `control` at the end of the page's top-level controls, placed in `variant`.
class AddControlCommand final : public EditCommand {
public:
    AddControlCommand(model::PageId page, model::Control control, model::LayoutVariantId variant,
                      model::Placement placement);
    [[nodiscard]] foundation::Result<model::Project>
    apply(const model::Project& project) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "edit.addControl"; }

private:
    model::PageId page_;
    model::Control control_;
    model::LayoutVariantId variant_;
    model::Placement placement_;
};

// Removes the controls with their children and placements.
class DeleteControlsCommand final : public EditCommand {
public:
    explicit DeleteControlsCommand(std::vector<model::ControlId> controls);
    [[nodiscard]] foundation::Result<model::Project>
    apply(const model::Project& project) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "edit.delete"; }

private:
    std::vector<model::ControlId> controls_;
};

// Moves the controls' placements in `variant` by (dx, dy) canvas pt.
class MoveControlsCommand final : public EditCommand {
public:
    MoveControlsCommand(model::LayoutVariantId variant, std::vector<model::ControlId> controls,
                        std::int32_t dx, std::int32_t dy);
    [[nodiscard]] foundation::Result<model::Project>
    apply(const model::Project& project) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "edit.move"; }

private:
    model::LayoutVariantId variant_;
    std::vector<model::ControlId> controls_;
    std::int32_t dx_;
    std::int32_t dy_;
};

// Sets the control's placement in `variant`.
class ResizeControlCommand final : public EditCommand {
public:
    ResizeControlCommand(model::LayoutVariantId variant, model::ControlId control,
                         model::Placement placement);
    [[nodiscard]] foundation::Result<model::Project>
    apply(const model::Project& project) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "edit.resize"; }

private:
    model::LayoutVariantId variant_;
    model::ControlId control_;
    model::Placement placement_;
};

// Sets one `props` entry.
class SetPropertyCommand final : public EditCommand {
public:
    SetPropertyCommand(model::ControlId control, std::string key, model::PropertyValue value);
    [[nodiscard]] foundation::Result<model::Project>
    apply(const model::Project& project) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "edit.setProperty"; }

private:
    model::ControlId control_;
    std::string key_;
    model::PropertyValue value_;
};

// Sets `style.color` ("palette.<slot>"); nullopt removes it.
class SetStyleColorCommand final : public EditCommand {
public:
    SetStyleColorCommand(model::ControlId control, std::optional<std::string> paletteRef);
    [[nodiscard]] foundation::Result<model::Project>
    apply(const model::Project& project) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "edit.setColor"; }

private:
    model::ControlId control_;
    std::optional<std::string> paletteRef_;
};

class RenameControlCommand final : public EditCommand {
public:
    RenameControlCommand(model::ControlId control, std::string name);
    [[nodiscard]] foundation::Result<model::Project>
    apply(const model::Project& project) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "edit.rename"; }

private:
    model::ControlId control_;
    std::string name_;
};

// Replaces the control's whole binding list.
class SetBindingsCommand final : public EditCommand {
public:
    SetBindingsCommand(model::ControlId control, std::vector<model::Binding> bindings);
    [[nodiscard]] foundation::Result<model::Project>
    apply(const model::Project& project) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "edit.setBindings"; }

private:
    model::ControlId control_;
    std::vector<model::Binding> bindings_;
};

// A new control of `type` for `project` (not yet added): unique id from the type id, name =
// displayName + number, `label` prop = name; one binding per channel: knob, fader, xyPad x/y and
// button → cc (lowest controller from 20 unused on the default channel), inout; drumPad → note
// (lowest from 36 unused), out; label and group → none.
[[nodiscard]] model::Control newControl(const registry::ControlTypeDefinition& type,
                                        const model::Project& project);

}  // namespace ms::editing
