#include "ms/ui_juce/editor/EditorView.h"

// ponytail: contract stub, WP-12 replaces it

namespace ms::ui_juce {

struct EditorView::Impl {};

EditorView::EditorView(UiDeps /*deps*/) : impl_(std::make_unique<Impl>()) {}

EditorView::~EditorView() = default;

}  // namespace ms::ui_juce
