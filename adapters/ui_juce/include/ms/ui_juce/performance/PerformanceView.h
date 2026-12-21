#pragma once

#include "ms/ui_juce/UiDeps.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace ms::ui_juce {

// Performance Mode: surface, strip with page tabs, connection summary and the lock control (WP-11).
// Owns its presentation models. Thread: main (message thread).
class PerformanceView final : public juce::Component {
public:
    explicit PerformanceView(UiDeps deps);
    ~PerformanceView() override;
    PerformanceView(const PerformanceView&) = delete;
    PerformanceView& operator=(const PerformanceView&) = delete;
    PerformanceView(PerformanceView&&) = delete;
    PerformanceView& operator=(PerformanceView&&) = delete;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::ui_juce
