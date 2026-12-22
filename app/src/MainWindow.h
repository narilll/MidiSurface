#pragma once

#include "ms/foundation/Signal.h"
#include "ms/ui_juce/UiDeps.h"
#include "ms/ui_juce/chrome/Chrome.h"
#include "ms/ui_juce/notices/NoticeOverlay.h"

#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace ms::app {

// The one window. Its content is a root holding the view of AppFacade::mode() (library, editor,
// performance) with the NoticeOverlay (toasts and banners, UI_UX_SPEC §11) on top. The view swap
// is deferred to the message loop so a view is never destroyed inside its own callback. A timer
// drains inbound MIDI while the library is shown. Thread: main.
// Silenced: JUCE window plus its async-update and timer mixins; JUCE bases are non-copyable
// NOLINTNEXTLINE(misc-multiple-inheritance,cppcoreguidelines-special-member-functions)
class MainWindow final : public juce::DocumentWindow,
                         private juce::AsyncUpdater,
                         private juce::Timer {
public:
    MainWindow(ui_juce::UiDeps deps, ui_juce::Typefaces faces);
    ~MainWindow() override;

    void closeButtonPressed() override;
    // The safe-area insets changed (rotation, Stage Manager, status bar): lay the views out again.
    void parentSizeChanged() override;
    // The project files changed behind the library view (library sync): the list is read again.
    void libraryChanged();

private:
    void handleAsyncUpdate() override;
    void timerCallback() override;
    void showMode();
#if JUCE_DEBUG
    void debugStart();
#endif

    // The mode view below, the notice overlay above, both filling the window.
    class Root final : public juce::Component {
    public:
        explicit Root(ui_juce::UiDeps deps);
        void setView(std::unique_ptr<juce::Component> view);
        void reloadLibrary();
        void resized() override;
        void debugKey(const juce::KeyPress& key);  // the debug screenshot hooks
        void debugTap(juce::Point<float> p);

    private:
        std::unique_ptr<juce::Component> view_;
        ui_juce::NoticeOverlay overlay_;
    };

    ui_juce::UiDeps deps_;
    ui_juce::MsLookAndFeel look_;  // the default look while the window exists
    Root* root_ = nullptr;         // owned by the window as its content
    application::Mode shownMode_ = application::Mode::library;
    foundation::Connection changed_;
};

}  // namespace ms::app
