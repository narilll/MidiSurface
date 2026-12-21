#include "MainWindow.h"

#include "ms/ui_juce/editor/EditorView.h"
#include "ms/ui_juce/library/LibraryView.h"
#include "ms/ui_juce/performance/PerformanceView.h"
#include "ms/ui_juce/render/Render.h"

namespace ms::app {

MainWindow::MainWindow(ui_juce::UiDeps deps)
    : juce::DocumentWindow("MidiSurface",
                           ui_juce::toColour(deps.theme.colour("color.surface.base")),
                           juce::DocumentWindow::allButtons),
      deps_(deps), look_(deps.theme) {
    juce::LookAndFeel::setDefaultLookAndFeel(&look_);
    setUsingNativeTitleBar(true);
    auto root = std::make_unique<Root>(deps_);
    root_ = root.get();
    root_->setSize(1024, 768);
    setContentOwned(root.release(), true);
    showMode();
#if JUCE_IOS
    setFullScreen(true);
#else
    setResizable(true, false);
    centreWithSize(1024, 768);
#endif
    changed_ = deps.facade.changed.connect([this] {
        if (deps_.facade.mode() != shownMode_) {
            triggerAsyncUpdate();
        }
    });
    startTimerHz(10);
}

MainWindow::~MainWindow() {
    stopTimer();
    cancelPendingUpdate();
    clearContentComponent();
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}

void MainWindow::closeButtonPressed() {
    if (auto* application = juce::JUCEApplicationBase::getInstance()) {
        application->systemRequestedQuit();
    }
}

void MainWindow::parentSizeChanged() {
    juce::DocumentWindow::parentSizeChanged();
    if (root_ != nullptr) {
        root_->resized();
    }
}

void MainWindow::handleAsyncUpdate() {
    if (deps_.facade.mode() != shownMode_) {
        showMode();
    }
}

void MainWindow::timerCallback() {
    auto& facade = deps_.facade;
    if (facade.mode() == application::Mode::library) {
        facade.frame();  // the views call frame() in edit and performance
    }
}

void MainWindow::showMode() {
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
    root_->setView(std::move(view));
    if (isShowing()) {
        shown->grabKeyboardFocus();  // the editor's shortcuts work without a first click
    }
}

MainWindow::Root::Root(ui_juce::UiDeps deps) : overlay_(deps) { addAndMakeVisible(overlay_); }

void MainWindow::Root::setView(std::unique_ptr<juce::Component> view) {
    view_ = std::move(view);
    addAndMakeVisible(*view_);
    overlay_.toFront(false);
    resized();
}

void MainWindow::Root::resized() {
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
