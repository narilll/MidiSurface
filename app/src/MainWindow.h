#pragma once

#include "ModeRoot.h"

#include "ms/ui_juce/UiDeps.h"
#include "ms/ui_juce/chrome/Chrome.h"

#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace ms::app {

// The one window. Its content is a ModeRoot (the view of AppFacade::mode() with the notice
// overlay). A timer drains inbound MIDI while the library is shown. Thread: main. Silenced: JUCE
// window plus its timer mixin; JUCE bases are non-copyable
// NOLINTNEXTLINE(misc-multiple-inheritance,cppcoreguidelines-special-member-functions)
class MainWindow final : public juce::DocumentWindow, private juce::Timer {
public:
    MainWindow(ui_juce::UiDeps deps, ui_juce::Typefaces faces);
    ~MainWindow() override;

    void closeButtonPressed() override;
    // The safe-area insets changed (rotation, Stage Manager, status bar): lay the views out again.
    void parentSizeChanged() override;
    // The project files changed behind the library view (library sync): the list is read again.
    void libraryChanged();

private:
    void timerCallback() override;
#if JUCE_DEBUG
    void debugStart();
#endif

    ui_juce::UiDeps deps_;
    ui_juce::MsLookAndFeel look_;  // the default look while the window exists
    ModeRoot* root_ = nullptr;     // owned by the window as its content
};

}  // namespace ms::app
