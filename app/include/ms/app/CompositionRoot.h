#pragma once

#include <memory>

namespace juce {
class DocumentWindow;
}

namespace ms::app {

// Builds every object of the application and hands each its dependencies through constructors
// (ADR-16). Empty for now: it only owns the main window. Thread: main.
class CompositionRoot {
public:
    struct Options {
        bool showMainWindow = true;  // false: the window object exists but is never put on screen
    };

    explicit CompositionRoot(const Options& options);
    ~CompositionRoot();
    CompositionRoot(const CompositionRoot&) = delete;
    CompositionRoot& operator=(const CompositionRoot&) = delete;
    CompositionRoot(CompositionRoot&&) = delete;
    CompositionRoot& operator=(CompositionRoot&&) = delete;

    [[nodiscard]] bool hasMainWindow() const;
    [[nodiscard]] bool mainWindowVisible() const;
    void shutdown();

private:
    std::unique_ptr<juce::DocumentWindow> mainWindow_;
};

}  // namespace ms::app
