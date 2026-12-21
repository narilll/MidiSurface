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
      deps_(deps) {
    setUsingNativeTitleBar(true);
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
}

void MainWindow::closeButtonPressed() {
    if (auto* application = juce::JUCEApplicationBase::getInstance()) {
        application->systemRequestedQuit();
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
    if (facade.mode() == application::Mode::performance) {
        return;  // no dialogs during play; the notices wait until it ends
    }
    // ponytail: an alert per notice; the toast and banner NoticeModel of UI_UX_SPEC.md §11 later.
    while (auto notice = facade.takeNotice()) {
        const auto icon = notice->severity == application::Notice::Severity::info
                              ? juce::MessageBoxIconType::InfoIcon
                              : juce::MessageBoxIconType::WarningIcon;
        juce::AlertWindow::showMessageBoxAsync(icon, "MidiSurface", notice->text);
    }
}

void MainWindow::showMode() {
    shownMode_ = deps_.facade.mode();
    const auto size =
        shown_ ? getContentComponent()->getBounds() : juce::Rectangle<int>(0, 0, 1024, 768);
    juce::Component* view = nullptr;
    switch (shownMode_) {
    case application::Mode::library:
        view = new ui_juce::LibraryView(deps_);
        break;
    case application::Mode::edit:
        view = new ui_juce::EditorView(deps_);
        break;
    case application::Mode::performance:
        view = new ui_juce::PerformanceView(deps_);
        break;
    }
    setContentOwned(view, !shown_);
    if (shown_) {
        view->setBounds(size.withZeroOrigin());
        view->grabKeyboardFocus();  // the editor's shortcuts work without a first click
    }
    shown_ = true;
}

}  // namespace ms::app
