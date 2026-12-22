#include "ModeRoot.h"

#include "ms/ui_juce/editor/EditorView.h"
#include "ms/ui_juce/library/LibraryView.h"
#include "ms/ui_juce/performance/PerformanceView.h"

#include <utility>

namespace ms::app {

ModeRoot::ModeRoot(ui_juce::UiDeps deps) : deps_(deps), overlay_(deps) {
    addAndMakeVisible(overlay_);
    showMode();
    changed_ = deps_.facade.changed.connect([this] {
        if (deps_.facade.mode() != shownMode_) {
            triggerAsyncUpdate();
        }
    });
}

ModeRoot::~ModeRoot() { cancelPendingUpdate(); }

void ModeRoot::handleAsyncUpdate() {
    if (deps_.facade.mode() != shownMode_) {
        showMode();
    }
}

void ModeRoot::showMode() {
    shownMode_ = deps_.facade.mode();
    std::unique_ptr<juce::Component> view;
    switch (shownMode_) {
    case application::Mode::library:
        view = std::make_unique<ui_juce::LibraryView>(deps_);
        break;
    case application::Mode::edit:
        view = std::make_unique<ui_juce::EditorView>(deps_);
        break;
    case application::Mode::performance:
        view = std::make_unique<ui_juce::PerformanceView>(deps_);
        break;
    }
    auto* shown = view.get();
    view_ = std::move(view);
    addAndMakeVisible(*view_);
    overlay_.toFront(false);
    resized();
    if (isShowing()) {
        shown->grabKeyboardFocus();  // the editor's shortcuts work without a first click
    }
}

void ModeRoot::reloadLibrary() {
    if (auto* library = dynamic_cast<ui_juce::LibraryView*>(view_.get())) {
        library->reload();
    }
}

void ModeRoot::debugKey(const juce::KeyPress& key) {
    if (view_ != nullptr) {
        view_->keyPressed(key);
    }
}

void ModeRoot::debugTap(juce::Point<float> p) {
    auto* target = getComponentAt(p.toInt());
    if (target == nullptr) {
        return;
    }
    const auto local = target->getLocalPoint(this, p);
    const auto now = juce::Time::getCurrentTime();
    const juce::MouseEvent e{juce::Desktop::getInstance().getMainMouseSource(),
                             local,
                             {},
                             juce::MouseInputSource::defaultPressure,
                             juce::MouseInputSource::defaultOrientation,
                             juce::MouseInputSource::defaultRotation,
                             juce::MouseInputSource::defaultTiltX,
                             juce::MouseInputSource::defaultTiltY,
                             target,
                             target,
                             now,
                             local,
                             now,
                             1,
                             false};
    target->mouseDown(e);
    target->mouseUp(e);
}

void ModeRoot::resized() {
    // Set explicitly as well: an inset change keeps the bounds, so setBounds alone would not
    // lay the views out again.
    if (view_ != nullptr) {
        view_->setBounds(getLocalBounds());
        view_->resized();
    }
    overlay_.setBounds(getLocalBounds());
    overlay_.repaint();
}

}  // namespace ms::app
