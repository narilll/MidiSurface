#pragma once

#include "ms/editing/Clipboard.h"
#include "ms/editing/EditCommand.h"
#include "ms/foundation/Result.h"
#include "ms/model/Project.h"
#include "ms/registry/ControlTypeRegistry.h"

#include <cstddef>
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

// Round 2 (R2-03). Page and project commands; name rules: page 1-64, project 1-100 trimmed
// characters (E_LENGTH); grid size range of DATA_MODEL.md §6.1.

// Adds an empty page at the end with an empty PageLayout for every variant.
class AddPageCommand final : public EditCommand {
public:
    AddPageCommand(model::PageId id, std::string name);
    [[nodiscard]] foundation::Result<model::Project>
    apply(const model::Project& project) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "edit.addPage"; }

private:
    model::PageId id_;
    std::string name_;
};

class RenamePageCommand final : public EditCommand {
public:
    RenamePageCommand(model::PageId page, std::string name);
    [[nodiscard]] foundation::Result<model::Project>
    apply(const model::Project& project) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "edit.renamePage"; }

private:
    model::PageId page_;
    std::string name_;
};

// Replaces the page's backdrop; colour "#RRGGBB" (E_PATTERN), dim 0-1 (E_RANGE).
class SetPageBackgroundCommand final : public EditCommand {
public:
    SetPageBackgroundCommand(model::PageId page, model::PageBackground background);
    [[nodiscard]] foundation::Result<model::Project>
    apply(const model::Project& project) const override;
    [[nodiscard]] std::string_view name() const noexcept override {
        return "edit.setPageBackground";
    }

private:
    model::PageId page_;
    model::PageBackground background_;
};

// Moves the page to `toIndex` (0-based, in the list after removal).
class MovePageCommand final : public EditCommand {
public:
    MovePageCommand(model::PageId page, std::size_t toIndex);
    [[nodiscard]] foundation::Result<model::Project>
    apply(const model::Project& project) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "edit.movePage"; }

private:
    model::PageId page_;
    std::size_t toIndex_;
};

// Removes the page with its controls; the last page is refused (E_LAST_PAGE).
class DeletePageCommand final : public EditCommand {
public:
    explicit DeletePageCommand(model::PageId page);
    [[nodiscard]] foundation::Result<model::Project>
    apply(const model::Project& project) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "edit.deletePage"; }

private:
    model::PageId page_;
};

// Adds the preset (a scene) or replaces the one with that id, keeping its position. Name 1-100
// characters (E_LENGTH), values 0-1 (E_RANGE), at most 256 presets (E_LIMIT).
class StorePresetCommand final : public EditCommand {
public:
    StorePresetCommand(std::string id, std::string name, std::vector<model::PresetEntry> values);
    [[nodiscard]] foundation::Result<model::Project>
    apply(const model::Project& project) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "edit.storePreset"; }

private:
    std::string id_;
    std::string name_;
    std::vector<model::PresetEntry> values_;
};

// Removes the preset; an unknown id is edit.unknown_preset.
class DeletePresetCommand final : public EditCommand {
public:
    explicit DeletePresetCommand(std::string id);
    [[nodiscard]] foundation::Result<model::Project>
    apply(const model::Project& project) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "edit.deletePreset"; }

private:
    std::string id_;
};

// Sets the variant's grid (size and snap).
class SetGridCommand final : public EditCommand {
public:
    SetGridCommand(model::LayoutVariantId variant, model::GridSpec grid);
    [[nodiscard]] foundation::Result<model::Project>
    apply(const model::Project& project) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "edit.setGrid"; }

private:
    model::LayoutVariantId variant_;
    model::GridSpec grid_;
};

class SetFitCommand final : public EditCommand {
public:
    SetFitCommand(model::LayoutVariantId variant, model::FitMode fit);
    [[nodiscard]] foundation::Result<model::Project>
    apply(const model::Project& project) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "edit.setFit"; }

private:
    model::LayoutVariantId variant_;
    model::FitMode fit_;
};

// Sets meta.name.
class RenameProjectCommand final : public EditCommand {
public:
    explicit RenameProjectCommand(std::string name);
    [[nodiscard]] foundation::Result<model::Project>
    apply(const model::Project& project) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "edit.renameProject"; }

private:
    std::string name_;
};

// Adds the clipboard's controls to `page` (T-124): new ids for every control and child, bindings
// kept, placements in `variant` moved by (offset, offset) canvas pt and clamped into the canvas.
class PasteControlsCommand final : public EditCommand {
public:
    PasteControlsCommand(Clipboard clipboard, model::PageId page, model::LayoutVariantId variant,
                         std::int32_t offset);
    [[nodiscard]] foundation::Result<model::Project>
    apply(const model::Project& project) const override;
    [[nodiscard]] std::string_view name() const noexcept override { return "edit.paste"; }

private:
    Clipboard clipboard_;
    model::PageId page_;
    model::LayoutVariantId variant_;
    std::int32_t offset_;
};

// A new control of `type` for `project` (not yet added): unique id from the type id, name =
// displayName + number, `label` prop = name; one binding per channel: knob, fader, xyPad x/y and
// button → cc (lowest controller from 20 unused on the default channel), inout; drumPad → note
// (lowest from 36 unused), out; label and group → none.
[[nodiscard]] model::Control newControl(const registry::ControlTypeDefinition& type,
                                        const model::Project& project);

}  // namespace ms::editing
