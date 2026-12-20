#include "ms/app/CompositionRoot.h"

#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace ms::app {

namespace {

class MainWindow final : public juce::DocumentWindow {
public:
    MainWindow()
        : juce::DocumentWindow("MidiSurface",
                               juce::LookAndFeel::getDefaultLookAndFeel().findColour(
                                   juce::ResizableWindow::backgroundColourId),
                               juce::DocumentWindow::allButtons) {
        setResizable(true, false);
        centreWithSize(1024, 768);
    }

    void closeButtonPressed() override {
        if (auto* application = juce::JUCEApplicationBase::getInstance()) {
            application->systemRequestedQuit();
        }
    }
};

}  // namespace

CompositionRoot::CompositionRoot(const Options& options)
    : mainWindow_(std::make_unique<MainWindow>()) {
    if (options.showMainWindow) {
        mainWindow_->setVisible(true);
    }
}

CompositionRoot::~CompositionRoot() = default;

bool CompositionRoot::hasMainWindow() const { return mainWindow_ != nullptr; }

bool CompositionRoot::mainWindowVisible() const {
    return mainWindow_ != nullptr && mainWindow_->isVisible();
}

void CompositionRoot::shutdown() { mainWindow_.reset(); }

}  // namespace ms::app
