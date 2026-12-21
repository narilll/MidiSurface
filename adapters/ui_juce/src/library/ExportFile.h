#pragma once

#include "ms/presentation/library/LibraryModel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace ms::ui_juce {

// UX-LIB-14: writes the project at `index` to a temporary "<name>.midisurface" and lets the user
// save it (macOS) or export it with the document picker (iOS). `fail` gets the message of a
// failure; cancellation is silent. `chooser` keeps the dialog alive. Thread: main.
inline void exportProjectFile(presentation::LibraryModel& model, std::size_t index,
                              std::unique_ptr<juce::FileChooser>& chooser,
                              std::function<void(const juce::String&)> fail) {
    const auto bytes = model.exportBytes(index);
    if (!bytes.ok()) {
        fail(juce::String::fromUTF8(bytes.error().message.c_str()));
        return;
    }
    // JUCE's iOS save picker exports an existing file, so the file is written first.
    const auto temp =
        juce::File::getSpecialLocation(juce::File::tempDirectory)
            .getChildFile(juce::String::fromUTF8(model.exportFileName(index).c_str()));
    if (!temp.replaceWithData(bytes.value().data(), bytes.value().size())) {
        fail("The file can't be written");
        return;
    }
    chooser = std::make_unique<juce::FileChooser>("Export project", temp, "*.midisurface");
    chooser->launchAsync(
        juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
            juce::FileBrowserComponent::warnAboutOverwriting,
        [temp, fail = std::move(fail)](const juce::FileChooser& fc) {
#if !JUCE_IOS
            const auto target = fc.getResult();
            if (target != juce::File() && target != temp && !temp.copyFileTo(target)) {
                fail("Export failed");
            }
#else
            juce::ignoreUnused(fc, fail);  // iOS: the picker already exported temp
#endif
        });
}

}  // namespace ms::ui_juce
