#pragma once

#include <memory>

namespace juce {
class DocumentWindow;
}

namespace ms::app {

// Builds every object of the application and hands each its dependencies through constructors
// (ADR-16). Empty for now: it only owns the main window and shows it. Thread: main.
class CompositionRoot {
public:
    CompositionRoot();
    ~CompositionRoot();
    CompositionRoot(const CompositionRoot&) = delete;
    CompositionRoot& operator=(const CompositionRoot&) = delete;
    CompositionRoot(CompositionRoot&&) = delete;
    CompositionRoot& operator=(CompositionRoot&&) = delete;

    [[nodiscard]] bool mainWindowVisible() const;

private:
    std::unique_ptr<juce::DocumentWindow> mainWindow_;
};

}  // namespace ms::app
