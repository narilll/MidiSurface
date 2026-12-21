#include "ms/ui_juce/notices/NoticeOverlay.h"

namespace ms::ui_juce {

// ponytail: contract stub, R2-09 replaces it
struct NoticeOverlay::Impl {};

// ponytail: contract stub, R2-09 replaces it
NoticeOverlay::NoticeOverlay(UiDeps /*deps*/) : impl_(std::make_unique<Impl>()) {
    setInterceptsMouseClicks(false, false);
}

NoticeOverlay::~NoticeOverlay() = default;

// ponytail: contract stub, R2-09 replaces it
void NoticeOverlay::paint(juce::Graphics& /*g*/) {}

// ponytail: contract stub, R2-09 replaces it
void NoticeOverlay::resized() {}

// ponytail: contract stub, R2-09 replaces it
bool NoticeOverlay::hitTest(int /*x*/, int /*y*/) { return false; }

}  // namespace ms::ui_juce
