#include "MainWindow.h"

#include "ModeRoot.h"

#include "ms/ui_juce/render/Render.h"

#include <utility>

namespace ms::app {

MainWindow::MainWindow(ui_juce::UiDeps deps, ui_juce::Typefaces faces)
    : juce::DocumentWindow("MidiSurface",
                           ui_juce::toColour(deps.theme.colour("color.surface.base")),
                           juce::DocumentWindow::allButtons),
      deps_(deps), look_(deps.theme, std::move(faces)) {
    juce::LookAndFeel::setDefaultLookAndFeel(&look_);
    setUsingNativeTitleBar(true);
    auto root = std::make_unique<ModeRoot>(deps_);
    root_ = root.get();
    root_->setSize(1024, 768);
    setContentOwned(root.release(), true);
#if JUCE_IOS
    setFullScreen(true);
#else
    setResizable(true, false);
    centreWithSize(1024, 768);
#endif
#if JUCE_DEBUG
    debugStart();
#endif
    startTimerHz(10);
}

MainWindow::~MainWindow() {
    stopTimer();
    clearContentComponent();
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}

#if JUCE_DEBUG
// Screenshot hook for the simulator, which has no input tool here (debug builds only):
// MS_DEBUG_START=edit|performance opens the first project in that mode, MS_DEBUG_SELECT=1 then
// selects all, MS_DEBUG_PAGE=n shows page n (0-based, with MS_DEBUG_START),
// MS_DEBUG_TAP=x,y taps the window at that point (e.g. selects one control),
// MS_DEBUG_PANEL=connections|settings opens that panel, MS_DEBUG_SIZE=WxH sizes the macOS window,
// MS_DEBUG_SNAPSHOT=<file.png> writes the window content 3 s after start (the window may be off
// screen). Pass them with SIMCTL_CHILD_ on `xcrun simctl launch`.
void MainWindow::debugStart() {
    const auto env = [](const char* name) {
        return juce::SystemStats::getEnvironmentVariable(name, {});
    };
    if (const auto size = env("MS_DEBUG_SIZE"); size.containsChar('x')) {
        centreWithSize(size.upToFirstOccurrenceOf("x", false, false).getIntValue(),
                       size.fromFirstOccurrenceOf("x", false, false).getIntValue());
    }
    if (const auto start = env("MS_DEBUG_START"); start.isNotEmpty()) {
        auto& f = deps_.facade;
        if (const auto list = f.listProjects(); list.ok() && !list.value().empty()) {
            static_cast<void>(f.openProject(list.value().front().id,
                                            start == "performance" ? application::Mode::performance
                                                                   : application::Mode::edit));
            if (const auto page = env("MS_DEBUG_PAGE").getIntValue(); page > 0) {
                f.setCurrentPage(static_cast<std::size_t>(page));  // 0-based, for screenshots
            }
        }
    }
    juce::Timer::callAfterDelay(1500, [safe = juce::Component::SafePointer<MainWindow>(this),
                                       select = env("MS_DEBUG_SELECT"),
                                       panel = env("MS_DEBUG_PANEL"), tap = env("MS_DEBUG_TAP")] {
        if (safe == nullptr || safe->root_ == nullptr) {
            return;
        }
        if (select.isNotEmpty()) {
            safe->root_->debugKey(juce::KeyPress('A', juce::ModifierKeys::commandModifier, 0));
        }
        if (tap.isNotEmpty()) {
            safe->root_->debugTap({tap.upToFirstOccurrenceOf(",", false, false).getFloatValue(),
                                   tap.fromFirstOccurrenceOf(",", false, false).getFloatValue()});
        }
        if (panel == "settings") {
            safe->root_->debugKey(juce::KeyPress(',', juce::ModifierKeys::commandModifier, 0));
        }
        if (panel == "connections") {
            safe->root_->debugKey(juce::KeyPress(
                'K', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0));
        }
    });
    if (const auto file = env("MS_DEBUG_SNAPSHOT"); file.isNotEmpty()) {
        juce::Timer::callAfterDelay(3000, [safe = juce::Component::SafePointer<MainWindow>(this),
                                           file, hasPanel = env("MS_DEBUG_PANEL").isNotEmpty()] {
            if (safe != nullptr) {
                // Off the desktop the whole window paints, even where the screen hides it.
                // The window itself, so sheets over the content are in the picture.
                // A panel opened with MS_DEBUG_PANEL is its own window on macOS: that one.
                if (hasPanel) {
                    auto& desktop = juce::Desktop::getInstance();
                    for (int i = 0; i < desktop.getNumComponents(); ++i) {
                        auto* c = desktop.getComponent(i);
                        if (c != safe.getComponent() && c->isVisible()) {
                            const auto image =
                                c->createComponentSnapshot(c->getLocalBounds(), true, 2.F);
                            juce::File{file}.deleteFile();
                            juce::FileOutputStream out(juce::File{file});
                            juce::PNGImageFormat().writeImageToStream(image, out);
                            return;
                        }
                    }
                }
                auto* content = safe->getContentComponent();
                const auto area = content->getBoundsInParent();
                safe->removeFromDesktop();
                safe->setTopLeftPosition(0, 0);
                const auto image = safe->createComponentSnapshot(area, true, 2.F);
                juce::File{file}.deleteFile();
                juce::FileOutputStream out(juce::File{file});
                juce::PNGImageFormat().writeImageToStream(image, out);
            }
        });
    }
}
#endif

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

void MainWindow::libraryChanged() {
    if (root_ != nullptr) {
        root_->reloadLibrary();
    }
}

void MainWindow::timerCallback() {
    auto& facade = deps_.facade;
    if (facade.mode() == application::Mode::library) {
        facade.frame();  // the views call frame() in edit and performance
    }
}

}  // namespace ms::app
