#pragma once

#include "ms/foundation/Signal.h"
#include "ms/ui_juce/UiDeps.h"

#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace ms::app {

// The one window; switches its content to the view of AppFacade::mode() (library, editor,
// performance). The swap is deferred to the message loop so a view is never destroyed inside its
// own callback. A timer shows the facade's notices (not during performance, UX-PERF-05) and
// drains inbound MIDI while the library is shown. Thread: main.
class MainWindow final : public juce::DocumentWindow,
                         private juce::AsyncUpdater,
                         private juce::Timer {
public:
    explicit MainWindow(ui_juce::UiDeps deps);
    ~MainWindow() override;

    void closeButtonPressed() override;

private:
    void handleAsyncUpdate() override;
    void timerCallback() override;
    void showMode();

    ui_juce::UiDeps deps_;
    bool shown_ = false;
    application::Mode shownMode_ = application::Mode::library;
    foundation::Connection changed_;
};

}  // namespace ms::app
