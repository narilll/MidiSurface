#include "ms/ui_juce/performance/PerformanceView.h"

// ponytail: contract stub, WP-11 replaces it

namespace ms::ui_juce {

struct PerformanceView::Impl {};

PerformanceView::PerformanceView(UiDeps /*deps*/) : impl_(std::make_unique<Impl>()) {}

PerformanceView::~PerformanceView() = default;

}  // namespace ms::ui_juce
