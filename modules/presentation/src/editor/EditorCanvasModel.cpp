#include "ms/presentation/editor/EditorCanvasModel.h"

// ponytail: contract stub, WP-10 replaces it

namespace ms::presentation {

std::vector<PaletteItem> paletteItems(const registry::ControlTypeRegistry& /*types*/) { return {}; }

struct EditorCanvasModel::Impl {
    SurfaceScene scene;
    EditorOverlay overlay;
};

EditorCanvasModel::EditorCanvasModel(ModelDeps /*deps*/) : impl_(std::make_unique<Impl>()) {}

EditorCanvasModel::~EditorCanvasModel() = default;

void EditorCanvasModel::setViewport(foundation::Size /*viewport*/) {}

bool EditorCanvasModel::onFrame() { return false; }

const SurfaceScene& EditorCanvasModel::scene() const { return impl_->scene; }

const EditorOverlay& EditorCanvasModel::overlay() const { return impl_->overlay; }

void EditorCanvasModel::pointer(const PointerInput& /*input*/) {}

std::optional<model::ControlId> EditorCanvasModel::selection() const { return std::nullopt; }

void EditorCanvasModel::addControl(std::string_view /*type*/) {}

void EditorCanvasModel::deleteSelection() {}

bool EditorCanvasModel::gridSnap() const { return true; }

void EditorCanvasModel::setGridSnap(bool /*on*/) {}

}  // namespace ms::presentation
