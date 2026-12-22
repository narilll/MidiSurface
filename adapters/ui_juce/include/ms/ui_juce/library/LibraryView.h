#pragma once

#include "ms/ui_juce/UiDeps.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace ms::ui_juce {

// Project library: list, New, Open, Play, Delete (WP-11). Owns its presentation models. Thread:
// main (message thread).
class LibraryView final : public juce::Component {
public:
    explicit LibraryView(UiDeps deps);
    ~LibraryView() override;
    LibraryView(const LibraryView&) = delete;
    LibraryView& operator=(const LibraryView&) = delete;
    LibraryView(LibraryView&&) = delete;
    LibraryView& operator=(LibraryView&&) = delete;

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;
    // The library changed behind the view (the AUv3 library sync): re-reads the list. Waits while
    // a dialog is open, because its callbacks hold a row index.
    void reload();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ms::ui_juce
