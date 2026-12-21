#pragma once

#include "ms/ui_juce/UiDeps.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace ms::ui_juce {

// Edit Mode: toolbar, palette, canvas, inspector and binding editor (WP-12). Owns its presentation
// models. Thread: main (message thread).
class EditorView final : public juce::Component {
public:
    explicit EditorView(UiDeps deps);
    ~EditorView() override;
    EditorView(const EditorView&) = delete;
    EditorView& operator=(const EditorView&) = delete;
    EditorView(EditorView&&) = delete;
    EditorView& operator=(EditorView&&) = delete;

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::ui_juce
