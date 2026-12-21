#pragma once

#include "ms/ui_juce/UiDeps.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace ms::ui_juce {

// Toasts bottom centre and banners at the top over the mode view (R2-09), driven by a
// NoticeModel it owns; transparent to clicks outside them. Thread: main (message thread).
class NoticeOverlay final : public juce::Component {
public:
    explicit NoticeOverlay(UiDeps deps);
    ~NoticeOverlay() override;
    NoticeOverlay(const NoticeOverlay&) = delete;
    NoticeOverlay& operator=(const NoticeOverlay&) = delete;
    NoticeOverlay(NoticeOverlay&&) = delete;
    NoticeOverlay& operator=(NoticeOverlay&&) = delete;

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool hitTest(int x, int y) override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::ui_juce
