#pragma once

#include "ms/foundation/Geometry.h"
#include "ms/foundation/Result.h"
#include "ms/foundation/Signal.h"
#include "ms/model/Project.h"
#include "ms/presentation/ModelDeps.h"
#include "ms/presentation/paint/Scene.h"
#include "ms/registry/ControlTypeRegistry.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ms::presentation {

// One palette tile (UX-PAL-01/02): a control type plus the props and style set on insertion.
struct PaletteItem {
    std::string type;   // control type id
    std::string title;  // caption; the new control is named "<title> n"
    std::string icon;   // "ctl.*" icon id (DESIGN_SYSTEM.md §10.2)
    model::PropertyBag props;
    model::Style style;
    std::string section;  // palette group legend: "CONTINUOUS", "TRIGGERS", "NOTES", "LAYOUT"
    friend bool operator==(const PaletteItem&, const PaletteItem&) = default;
};

// The fixed tile order, grouped by section; a tile whose type is not registered is skipped.
// Thread: main.
[[nodiscard]] std::vector<PaletteItem> paletteItems(const registry::ControlTypeRegistry& types);

// Selection overlay in viewport pt.
struct EditorOverlay {
    std::optional<foundation::Rect> selection;  // bounding box of the selection
    std::array<foundation::Rect, 8> handles{};  // clockwise from top-left
    bool handlesVisible = false;
    float gridStep = 0;  // viewport pt between grid dots; 0 = no grid
    foundation::Rect canvasRect;
    std::vector<foundation::Rect> selected;      // one outline per selected control
    std::optional<foundation::Rect> marquee;     // while a marquee drag runs
    std::optional<foundation::Rect> learnArmed;  // the control MIDI learn waits for
    friend bool operator==(const EditorOverlay&, const EditorOverlay&) = default;
};

// One page tab of the Edit Mode tab bar (UX-PAGE-01..05).
struct PageTab {
    std::string name;
    bool active = false;
    friend bool operator==(const PageTab&, const PageTab&) = default;
};

// Edit Mode canvas: selection at page scope, move, resize, grid snap, add, delete, clipboard,
// pages (WP-10, R2-06). Every operation: Thread: main.
class EditorCanvasModel {
public:
    explicit EditorCanvasModel(ModelDeps deps);
    ~EditorCanvasModel();
    EditorCanvasModel(const EditorCanvasModel&) = delete;
    EditorCanvasModel& operator=(const EditorCanvasModel&) = delete;
    EditorCanvasModel(EditorCanvasModel&&) = delete;
    EditorCanvasModel& operator=(EditorCanvasModel&&) = delete;

    void setViewport(foundation::Size viewport);
    [[nodiscard]] bool onFrame();  // true when scene or overlay changed (repaint)
    [[nodiscard]] const SurfaceScene& scene() const;
    [[nodiscard]] const EditorOverlay& overlay() const;
    void pointer(const PointerInput& input);
    // The control when exactly one is selected.
    [[nodiscard]] std::optional<model::ControlId> selection() const;
    [[nodiscard]] const std::vector<model::ControlId>& selectedControls() const;  // page order
    void selectAll();
    void clearSelection();
    void setSelectMode(bool on);  // touch multi-select, UX-SEL-05
    [[nodiscard]] bool selectMode() const;
    void nudge(std::int32_t dx, std::int32_t dy);  // canvas pt, UX-EDIT-07
    void copy();
    void cut();
    void paste();
    void duplicate();
    [[nodiscard]] bool canPaste() const;
    // Palette drop (UX-EDIT-03): centred on the point, snapped; outside the canvas: nothing.
    void addControlAt(std::string_view type, foundation::Point viewportPoint);
    void addControlAt(const PaletteItem& item, foundation::Point viewportPoint);
    [[nodiscard]] std::vector<PageTab> pages() const;
    void selectPage(std::size_t index);
    [[nodiscard]] foundation::Result<void> addPage();
    [[nodiscard]] foundation::Result<void> renamePage(std::size_t index, std::string_view name);
    [[nodiscard]] foundation::Result<void> movePage(std::size_t from, std::size_t to);
    [[nodiscard]] foundation::Result<void> deletePage(std::size_t index);
    // Default size at the first free grid position, else the canvas centre; selects it.
    void addControl(std::string_view type);
    void addControl(const PaletteItem& item);
    void deleteSelection();
    [[nodiscard]] bool gridSnap() const;
    void setGridSnap(bool on);

    // Observers connect to the signal itself.

    // NOLINTNEXTLINE(cppcoreguidelines-non-private-member-variables-in-classes,misc-non-private-member-variables-in-classes)
    foundation::Signal<> selectionChanged;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::presentation
