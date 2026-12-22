#pragma once

#include "ms/foundation/Signal.h"
#include "ms/ui_juce/UiDeps.h"
#include "ms/ui_juce/notices/NoticeOverlay.h"

#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace ms::app {

// The content of the app window and of the plug-in editor: the view of AppFacade::mode() (library,
// editor, performance) with the NoticeOverlay (toasts and banners, UI_UX_SPEC §11) on top. The view
// swap is deferred to the message loop so a view is never destroyed inside its own callback.
// Thread: main.
// NOLINTNEXTLINE(cppcoreguidelines-special-member-functions)
class ModeRoot final : public juce::Component, private juce::AsyncUpdater {
public:
    explicit ModeRoot(ui_juce::UiDeps deps);
    ~ModeRoot() override;

    void reloadLibrary();  // the project files changed behind the library view
    void resized() override;
    void debugKey(const juce::KeyPress& key);  // the debug screenshot hooks
    void debugTap(juce::Point<float> p);

private:
    void handleAsyncUpdate() override;
    void showMode();

    ui_juce::UiDeps deps_;
    std::unique_ptr<juce::Component> view_;
    ui_juce::NoticeOverlay overlay_;
    application::Mode shownMode_ = application::Mode::library;
    foundation::Connection changed_;
};

}  // namespace ms::app
