#pragma once

#include "ms/foundation/Geometry.h"
#include "ms/foundation/Signal.h"
#include "ms/model/Project.h"
#include "ms/presentation/ModelDeps.h"
#include "ms/presentation/paint/Scene.h"
#include "ms/registry/ControlTypeRegistry.h"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ms::presentation {

struct PaletteItem {
    std::string type;   // control type id
    std::string title;  // displayName
    friend bool operator==(const PaletteItem&, const PaletteItem&) = default;
};

// Registered types with touch, plus label, in registration order (WP-10). Thread: main.
[[nodiscard]] std::vector<PaletteItem> paletteItems(const registry::ControlTypeRegistry& types);

// Selection overlay in viewport pt.
struct EditorOverlay {
    std::optional<foundation::Rect> selection;
    std::array<foundation::Rect, 8> handles{};  // clockwise from top-left
    bool handlesVisible = false;
    float gridStep = 0;  // viewport pt between grid dots; 0 = no grid
    foundation::Rect canvasRect;
    friend bool operator==(const EditorOverlay&, const EditorOverlay&) = default;
};

// Edit Mode canvas: single selection, move, resize, grid snap, add, delete (WP-10). Every
// operation: Thread: main.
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
    [[nodiscard]] std::optional<model::ControlId> selection() const;
    // Default size at the first free grid position, else the canvas centre; selects it.
    void addControl(std::string_view type);
    void deleteSelection();
    [[nodiscard]] bool gridSnap() const;
    void setGridSnap(bool on);

    foundation::Signal<> selectionChanged;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::presentation
