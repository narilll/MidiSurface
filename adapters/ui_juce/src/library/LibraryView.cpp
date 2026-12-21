#include "ms/ui_juce/library/LibraryView.h"

// ponytail: contract stub, WP-11 replaces it

namespace ms::ui_juce {

struct LibraryView::Impl {};

LibraryView::LibraryView(UiDeps /*deps*/) : impl_(std::make_unique<Impl>()) {}

LibraryView::~LibraryView() = default;

}  // namespace ms::ui_juce
