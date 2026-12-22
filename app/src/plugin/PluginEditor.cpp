#include "PluginEditor.h"

#include "BundledTypefaces.h"

namespace ms::app {

PluginEditor::PluginEditor(PluginProcessor& processor)
    : juce::AudioProcessorEditor(processor), processor_(processor),
      look_(processor.root().uiDeps().theme, bundledTypefaces()),
      modeRoot_(processor.root().uiDeps()),
      vblank_(this, [this] { processor_.displayRefreshed(); }) {
    setLookAndFeel(&look_);
    addAndMakeVisible(modeRoot_);
    setResizable(true, true);
    setResizeLimits(kMinWidth, kMinHeight, 4096, 4096);
    setSize(kDefaultWidth, kDefaultHeight);
}

PluginEditor::~PluginEditor() {
    juce::PopupMenu::dismissAllActiveMenus();  // menus hold this editor's look
    setLookAndFeel(nullptr);
}

void PluginEditor::resized() { modeRoot_.setBounds(getLocalBounds()); }

}  // namespace ms::app
