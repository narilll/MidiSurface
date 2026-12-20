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
#if JUCE_IOS
        setFullScreen(true);
#else
        setResizable(true, false);
        centreWithSize(1024, 768);
#endif
    }

    void closeButtonPressed() override {
        if (auto* application = juce::JUCEApplicationBase::getInstance()) {
            application->systemRequestedQuit();
        }
    }
};

}  // namespace

CompositionRoot::CompositionRoot() : mainWindow_(std::make_unique<MainWindow>()) {
    mainWindow_->setVisible(true);
}

CompositionRoot::~CompositionRoot() = default;

bool CompositionRoot::mainWindowVisible() const { return mainWindow_->isVisible(); }

}  // namespace ms::app
