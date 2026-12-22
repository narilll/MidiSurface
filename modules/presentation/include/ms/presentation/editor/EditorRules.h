#pragma once

#include "ms/control_engine/InputEvents.h"
#include "ms/design/Theme.h"
#include "ms/editing/EditCommand.h"
#include "ms/foundation/Geometry.h"
#include "ms/foundation/Result.h"
#include "ms/model/Project.h"
#include "ms/presentation/editor/BindingEditorModel.h"
#include "ms/presentation/editor/InspectorModel.h"
#include "ms/registry/ControlTypeRegistry.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

// The pure rules behind the editor models (WP-10): geometry, inspector and binding conversions over
// a Project. The models apply them through AppFacade; tests call them directly. Thread: any.
namespace ms::presentation::editor {

// UI_UX_SPEC.md §1.1 (screen pt).
inline constexpr float kTouchSlop = 8.F;
inline constexpr float kPointerSlop = 4.F;
inline constexpr float kHandleHitTouch = 44.F;
inline constexpr float kHandleHitPointer = 16.F;
inline constexpr float kHandleInsideLimit = 8.F;  // UX-HIT-02
// Nudges within this time of the previous one are one undo step (UX-EDIT-07).
inline constexpr std::chrono::milliseconds kNudgeCoalesce{1000};
inline constexpr std::int32_t kPasteOffset = 16;  // canvas pt per paste count (UX-EDIT-12)
inline constexpr std::size_t kMaxPages = 100;     // UX-PAGE-02

// Clockwise from top-left: TL, T, TR, R, BR, B, BL, L.
enum class Handle : std::uint8_t {
    topLeft,
    top,
    topRight,
    right,
    bottomRight,
    bottom,
    bottomLeft,
    left
};

// Handle centres on the corners and edge midpoints of `outline`, each `size` square.
[[nodiscard]] std::array<foundation::Rect, 8> handleRects(foundation::Rect outline, float size);
// The handle whose hit square (UX-HIT-02) holds `p`; `frame` is the control frame, `outline` the
// rect the handles sit on.
[[nodiscard]] std::optional<Handle> handleAt(foundation::Rect frame, foundation::Rect outline,
                                             foundation::Point p, control_engine::PointerKind kind);

// The type's minimum size; a horizontal fader swaps width and height.
[[nodiscard]] registry::SizeRule minimumSize(const registry::ControlTypeDefinition& type,
                                             const model::Control& control);
// Width and height of the control's container in `variant` (the canvas for top-level controls).
[[nodiscard]] registry::SizeRule containerSize(const model::Project& project,
                                               const model::LayoutVariant& variant,
                                               const model::ControlId& control);

// `start` moved by `delta` canvas pt; with grid.snap the start edge snaps to grid.size; then
// clamped into the container (UX-EDIT-05, UX-SNAP-03, UX-SNAP-05).
[[nodiscard]] model::Placement movedPlacement(model::Placement start, foundation::Point delta,
                                              const model::GridSpec& grid,
                                              registry::SizeRule container);
// `start` with the edges of `handle` moved by `delta`, snapped, clamped into the container, then
// grown to `minimum` by moving the dragged edges (UX-EDIT-06).
[[nodiscard]] model::Placement resizedPlacement(model::Placement start, Handle handle,
                                                foundation::Point delta,
                                                const model::GridSpec& grid,
                                                registry::SizeRule container,
                                                registry::SizeRule minimum);
// The first grid position, scanning rows from the top-left, where `size` overlaps no top-level
// placement of `page`; else the canvas centre (fast-plan WP-10).
[[nodiscard]] model::Placement freePlacement(const model::Page& page,
                                             const model::LayoutVariant& variant,
                                             registry::SizeRule size);

// Inspector fields of the control: name, x, y, width, height, the type's descriptors, style.color.
[[nodiscard]] std::vector<InspectorModel::Field>
inspectorFields(const model::Project& project, const model::ControlId& control,
                const registry::ControlTypeRegistry& types, const design::ResolvedTheme& theme);
// The command that sets field `key` to the text `value` (Error{validation} when it does not parse).
[[nodiscard]] foundation::Result<std::unique_ptr<editing::EditCommand>>
inspectorCommand(const model::Project& project, const model::ControlId& control,
                 const registry::ControlTypeRegistry& types, std::string_view key,
                 std::string_view value);

// Inspector fields of the project (empty selection, UX-SEL-09): "project.name", "grid.size",
// "grid.snap", "fit" (choices "contain", "stretch") of the first layout variant, then the backdrop
// of page `page`: "page.background.color" ("#RRGGBB" or ""), "page.background.image" ("" or
// "set"), and with an image "page.background.fit" (cover, contain, stretch) and
// "page.background.dim" (integer percent).
[[nodiscard]] std::vector<InspectorModel::Field> projectFields(const model::Project& project,
                                                               std::size_t page);
// The command that sets project field `key` to the text `value`; "page.background.image" takes the
// base64 text of the image, "" removes it.
[[nodiscard]] foundation::Result<std::unique_ptr<editing::EditCommand>>
projectCommand(const model::Project& project, std::size_t page, std::string_view key,
               std::string_view value);
// "Page n" with the smallest n >= 1 no page is named.
[[nodiscard]] std::string newPageName(const model::Project& project);

[[nodiscard]] BindingEditorModel::Row toRow(const model::Binding& binding);
// A binding row's integer field as typed (`field`: "channel", "number", "rangeMin", "rangeMax").
// "" gives `empty` when set; anything but a whole number is Error{validation, "E_TYPE"}.
[[nodiscard]] foundation::Result<int> parseRowInteger(std::string_view text, std::string_view field,
                                                      std::optional<int> empty = std::nullopt);
// Error{validation, "E_RANGE"} for a channel outside 0-16, a number outside 0-127 (or missing for
// note and cc), a range outside the message resolution; "E_MESSAGE_TYPE" for an unknown type.
[[nodiscard]] foundation::Result<model::Binding> fromRow(const BindingEditorModel::Row& row,
                                                         model::BindingId id);
// UX-BIND-03: a binding of the first channel, cc (lowest unused 1-119), note for drumPad, the
// keyboard form (no note) for a noteEvents channel.
[[nodiscard]] model::Binding newBinding(const model::Project& project,
                                        const model::Control& control,
                                        const registry::ControlTypeDefinition& type);

}  // namespace ms::presentation::editor
