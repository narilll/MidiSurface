#include "ms/ui_juce/library/LibraryView.h"

#include "ms/presentation/library/LibraryModel.h"
#include "ms/ui_juce/connections/Connections.h"
#include "ms/ui_juce/monitor/Monitor.h"
#include "ms/ui_juce/render/Render.h"
#include "ms/ui_juce/settings/Settings.h"

namespace ms::ui_juce {

namespace {
constexpr int kMaxIssueLines = 100;  // UX-LIB-13

juce::String text(const std::string& s) { return juce::String::fromUTF8(s.c_str()); }
}  // namespace

struct LibraryView::Impl final : juce::ListBoxModel {
    Impl(LibraryView& o, UiDeps d) : owner(o), deps(d), model(d.facade) {
        list.setModel(this);
        list.setRowHeight(static_cast<int>(d.theme.number("component.chrome.rowHeight")));
        list.setColour(juce::ListBox::backgroundColourId,
                       toColour(d.theme.colour("color.surface.base")));
        owner.addAndMakeVisible(list);
        add(newButton, "New", [this] { newProject(); });
        add(importButton, "Import…", [this] { importFile(); });
        add(openButton, "Open", [this] { openSelected(application::Mode::edit); });
        add(playButton, "Perform", [this] { openSelected(application::Mode::performance); });
        add(renameButton, "Rename…", [this] { renameSelected(""); });
        add(duplicateButton, "Duplicate", [this] { duplicateSelected(); });
        add(deleteButton, "Delete", [this] { confirmDelete(); });
        add(exportButton, "Export…", [this] { exportSelected(); });
        add(monitorButton, "Monitor", [this] { showMonitor(deps, monitorButton); });
        add(settingsButton, "Settings", [this] { showSettings(deps, settingsButton); });
        add(connectionsButton, "Connections",
            [this] { showConnections(deps.facade, deps.theme, connectionsButton); });
        add(emptyNewButton, "New project", [this] { newProject(); });
        add(emptyImportButton, "Import…", [this] { importFile(); });
        error.setColour(juce::Label::textColourId, toColour(d.theme.slot("amber").base));
        owner.addAndMakeVisible(error);
        model.refresh();
        list.updateContent();
        updateEmpty();
    }

    void add(juce::TextButton& b, const char* label, std::function<void()> fn) {
        b.setButtonText(juce::String::fromUTF8(label));
        b.setColour(juce::TextButton::buttonColourId,
                    toColour(deps.theme.colour("color.surface.raised")));
        b.setColour(juce::TextButton::textColourOffId,
                    toColour(deps.theme.colour("color.text.primary")));
        b.onClick = std::move(fn);
        owner.addAndMakeVisible(b);
    }

    bool isEmpty() const { return model.items().empty(); }

    void updateEmpty() {
        const auto empty = isEmpty();
        list.setVisible(!empty);
        emptyNewButton.setVisible(empty);
        emptyImportButton.setVisible(empty);
        owner.repaint();
    }

    void refresh() {
        model.refresh();
        list.updateContent();
        list.repaint();
        updateEmpty();
        error.setText(text(model.lastError().value_or("")), juce::dontSendNotification);
    }

    void fail(const foundation::Error& e) {
        refresh();
        error.setText(text(e.message), juce::dontSendNotification);
    }

    void report(const foundation::Result<void>& r) {
        refresh();
        if (!r.ok()) {
            fail(r.error());
        }
    }

    std::optional<std::size_t> selected() const {
        const auto row = list.getSelectedRow();
        if (row < 0 || static_cast<std::size_t>(row) >= model.items().size()) {
            return std::nullopt;
        }
        return static_cast<std::size_t>(row);
    }

    void selectId(const model::ProjectId& id) {
        refresh();
        if (const auto i = model.indexOf(id)) {
            list.selectRow(static_cast<int>(*i));
        }
    }

    // UX-LIB-13: header, then "path: message" rows (a plain list; the capped header text).
    void showIssues(const juce::String& title, std::vector<std::string> lines) {
        const auto total = lines.size();
        juce::String body;
        if (total > static_cast<std::size_t>(kMaxIssueLines)) {
            body << "More than 100 problems found; the first 100 are listed\n\n";
            lines.resize(kMaxIssueLines);
        } else if (total > 0) {
            body << juce::String(static_cast<int>(total)) << (total == 1 ? " problem" : " problems")
                 << " found\n\n";
        }
        for (const auto& l : lines) {
            body << text(l) << "\n";
        }
        notice = juce::AlertWindow::showScopedAsync(
            juce::MessageBoxOptions()
                .withIconType(juce::MessageBoxIconType::WarningIcon)
                .withTitle(title)
                .withMessage(body)
                .withButton("OK", 0)
                .withAssociatedComponent(&owner),
            nullptr);
    }

    void showError(const juce::String& title, const foundation::Error& e) {
        auto lines = presentation::LibraryModel::issueLines(e);
        if (lines.empty()) {
            lines.push_back(e.message);
        }
        showIssues(title, std::move(lines));
    }

    void newProject() {
        const auto r = model.createUntitled();
        if (r.ok()) {
            selectId(r.value());
        } else {
            fail(r.error());
        }
    }

    // Open runs after `report` because a mode change replaces this view.
    void openSelected(application::Mode target) {
        if (const auto row = selected()) {
            const auto r = model.open(*row, target);
            if (!r.ok()) {
                showError("This project can't be opened", r.error());  // UX-LIB-15
            }
            report(r);
        }
    }

    // UX-LIB-06: a name dialog; on a rejected name it opens again with the model's message.
    void renameSelected(const juce::String& problem) {
        const auto row = selected();
        if (!row) {
            return;
        }
        const auto index = *row;
        const auto current = text(model.items()[index].name);
        nameWindow = std::make_unique<juce::AlertWindow>("Rename project", problem,
                                                         juce::MessageBoxIconType::NoIcon, &owner);
        nameWindow->addTextEditor("name", current);
        nameWindow->addButton("Rename", 1, juce::KeyPress(juce::KeyPress::returnKey));
        nameWindow->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        auto* w = nameWindow.get();
        w->enterModalState(true, juce::ModalCallbackFunction::create([this, w, index](int result) {
                               const auto value = w->getTextEditorContents("name");
                               if (result != 1) {
                                   return;
                               }
                               const auto r = model.rename(index, value.toStdString());
                               if (!r.ok()) {
                                   juce::MessageManager::callAsync([this, msg = r.error().message] {
                                       renameSelected(text(msg));
                                   });
                                   return;
                               }
                               refresh();
                           }),
                           false);
    }

    void duplicateSelected() {
        if (const auto row = selected()) {
            const auto r = model.duplicate(*row);
            if (r.ok()) {
                selectId(r.value());
            } else {
                fail(r.error());
            }
        }
    }

    void confirmDelete() {  // UX-LIB-08
        const auto row = selected();
        if (!row) {
            return;
        }
        const auto index = *row;
        const auto name = text(model.items()[index].name);
        confirmBox = juce::AlertWindow::showScopedAsync(
            juce::MessageBoxOptions()
                .withIconType(juce::MessageBoxIconType::WarningIcon)
                .withTitle("Delete \"" + name + "\"?")
                .withMessage("The project and its saved values are removed from this device. "
                             "Exported files are not affected.")
                .withButton("Delete", 1)
                .withButton("Cancel", 0)
                .withAssociatedComponent(&owner),
            [this, index](int result) {
                if (result == 1) {
                    report(model.remove(index));
                }
            });
    }

    void importFile() {  // UX-LIB-09
        chooser = std::make_unique<juce::FileChooser>("Import project", juce::File(),
                                                      "*.midisurface;*.json");
        chooser->launchAsync(
            juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc) {
                const auto url = fc.getURLResult();
                if (url.isEmpty()) {
                    return;
                }
                auto in = url.createInputStream(
                    juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress));
                if (!in) {
                    error.setText("The file can't be read", juce::dontSendNotification);
                    return;
                }
                const auto bytes = in->readEntireStreamAsString().toStdString();
                doImport(bytes, application::ImportMode::refuseExisting);
            });
    }

    void doImport(const std::string& bytes, application::ImportMode mode) {
        const auto r = model.importBytes(bytes, mode);
        if (r.ok()) {
            selectId(r.value().id);
            if (!r.value().warnings.empty()) {  // UX-LIB-12
                std::vector<std::string> lines;
                for (const auto& w : r.value().warnings) {
                    lines.push_back((w.path.empty() ? std::string("(file)") : w.path) + ": " +
                                    w.message);
                }
                showIssues("Imported with warnings", std::move(lines));
            }
            return;
        }
        const auto& e = r.error();
        if (e.code == "app.import.exists") {  // UX-LIB-10: message = the existing project's name
            importConflict(bytes, e.message);
        } else if (e.code == "E_VERSION_NEWER") {
            showIssues("This file needs a newer version of MidiSurface", {e.message});
        } else {
            showError("This file can't be imported", e);  // UX-LIB-11
        }
    }

    void importConflict(const std::string& bytes, const std::string& existing) {
        confirmBox = juce::AlertWindow::showScopedAsync(
            juce::MessageBoxOptions()
                .withIconType(juce::MessageBoxIconType::QuestionIcon)
                .withTitle("A project with the same identity exists: \"" + text(existing) + "\"")
                .withMessage("Keep both, or replace the existing project (its port mapping is "
                             "kept, its saved values are discarded)?")
                .withButton("Keep both", 1)
                .withButton("Replace", 2)
                .withButton("Cancel", 0)
                .withAssociatedComponent(&owner),
            [this, bytes](int result) {
                if (result == 1) {
                    doImport(bytes, application::ImportMode::keepBoth);
                } else if (result == 2) {
                    doImport(bytes, application::ImportMode::replace);
                }
            });
    }

    void exportSelected() {  // UX-LIB-14
        const auto row = selected();
        if (!row) {
            return;
        }
        const auto bytes = model.exportBytes(*row);
        if (!bytes.ok()) {
            fail(bytes.error());
            return;
        }
        // JUCE's iOS save picker exports an existing file, so the file is written first.
        const auto temp = juce::File::getSpecialLocation(juce::File::tempDirectory)
                              .getChildFile(text(model.exportFileName(*row)));
        if (!temp.replaceWithData(bytes.value().data(), bytes.value().size())) {
            error.setText("The file can't be written", juce::dontSendNotification);
            return;
        }
        chooser = std::make_unique<juce::FileChooser>("Export project", temp, "*.midisurface");
        chooser->launchAsync(
            juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
                juce::FileBrowserComponent::warnAboutOverwriting,
            [this, temp](const juce::FileChooser& fc) {
#if !JUCE_IOS
                const auto target = fc.getResult();
                if (target != juce::File() && target != temp && !temp.copyFileTo(target)) {
                    error.setText("Export failed", juce::dontSendNotification);
                }
#else
                juce::ignoreUnused(fc, this);  // iOS: the picker already exported temp
#endif
            });
    }

    bool key(const juce::KeyPress& k) {
        const auto cmd = juce::ModifierKeys::commandModifier;
        const auto shift = juce::ModifierKeys::shiftModifier;
        const auto alt = juce::ModifierKeys::altModifier;
        if (k == juce::KeyPress('n', cmd, 0)) {
            newProject();
        } else if (k == juce::KeyPress('o', cmd, 0)) {
            importFile();
        } else if (k == juce::KeyPress('k', cmd | shift, 0)) {
            showConnections(deps.facade, deps.theme, connectionsButton);
        } else if (k == juce::KeyPress('m', cmd | alt, 0)) {
            showMonitor(deps, monitorButton);
        } else if (k == juce::KeyPress(',', cmd, 0)) {
            showSettings(deps, settingsButton);
        } else {
            return false;
        }
        return true;
    }

    // ListBoxModel
    int getNumRows() override { return static_cast<int>(model.items().size()); }

    void paintListBoxItem(int row, juce::Graphics& g, int width, int height,
                          bool isSelected) override {
        if (row < 0 || static_cast<std::size_t>(row) >= model.items().size()) {
            return;
        }
        const auto& item = model.items()[static_cast<std::size_t>(row)];
        const auto margin = static_cast<int>(deps.theme.number("space.3"));
        if (isSelected) {
            g.fillAll(toColour(deps.theme.colour("color.surface.raised")));
        }
        g.setColour(toColour(deps.theme.colour("color.text.primary")));
        g.setFont(juce::FontOptions(deps.theme.number("type.size.lg")));
        g.drawText(text(item.name), margin, 0, width / 2, height, juce::Justification::centredLeft,
                   true);
        g.setColour(toColour(deps.theme.colour("color.text.secondary")));
        g.setFont(juce::FontOptions(deps.theme.number("type.size.sm")));
        g.drawText(text(item.modified), width / 2, 0, (width / 2) - margin, height,
                   juce::Justification::centredRight, true);
    }

    void listBoxItemDoubleClicked(int row, const juce::MouseEvent& /*unused*/) override {
        list.selectRow(row);
        openSelected(application::Mode::edit);
    }

    LibraryView& owner;
    UiDeps deps;
    presentation::LibraryModel model;
    juce::ListBox list;
    juce::TextButton newButton, importButton, openButton, playButton, renameButton, duplicateButton,
        deleteButton, exportButton, monitorButton, settingsButton, connectionsButton,
        emptyNewButton, emptyImportButton;
    juce::Label error;
    juce::ScopedMessageBox confirmBox, notice;
    std::unique_ptr<juce::AlertWindow> nameWindow;
    std::unique_ptr<juce::FileChooser> chooser;
};

LibraryView::LibraryView(UiDeps deps) : impl_(std::make_unique<Impl>(*this, deps)) {
    setOpaque(true);
    setWantsKeyboardFocus(true);
    setSize(800, 600);
}

LibraryView::~LibraryView() { impl_->list.setModel(nullptr); }

bool LibraryView::keyPressed(const juce::KeyPress& k) { return impl_->key(k); }

void LibraryView::paint(juce::Graphics& g) {
    const auto& theme = impl_->deps.theme;
    g.fillAll(toColour(theme.colour("color.surface.base")));
    if (impl_->isEmpty()) {  // UX-LIB-16
        const auto c = getLocalBounds().getCentre();
        const auto row = static_cast<int>(theme.number("component.chrome.rowHeight"));
        const auto w = static_cast<int>(theme.number("component.chrome.emptyStateWidth"));
        g.setColour(toColour(theme.colour("color.text.primary")));
        g.setFont(juce::FontOptions(theme.number("type.size.lg")));
        g.drawText("No projects yet", c.x - (w / 2), c.y - (2 * row), w, row,
                   juce::Justification::centred);
        g.setColour(toColour(theme.colour("color.text.secondary")));
        g.setFont(juce::FontOptions(theme.number("type.size.md")));
        g.drawText("Create a surface or import a .midisurface file.", c.x - (w / 2), c.y - row, w,
                   row, juce::Justification::centred);
    }
}

void LibraryView::resized() {
    const auto& theme = impl_->deps.theme;
    const auto margin = static_cast<int>(theme.number("space.3"));
    const auto h = static_cast<int>(theme.number("component.chrome.inputHeight"));
    const auto bw = static_cast<int>(theme.number("component.chrome.tabMinWidth"));
    auto area = getLocalBounds().reduced(margin);

    auto bar = area.removeFromTop(h);
    for (auto* b : {&impl_->newButton, &impl_->importButton}) {
        b->setBounds(bar.removeFromLeft(bw));
        bar.removeFromLeft(margin / 2);
    }
    for (auto* b : {&impl_->connectionsButton, &impl_->settingsButton, &impl_->monitorButton}) {
        b->setBounds(bar.removeFromRight(bw + margin));
        bar.removeFromRight(margin / 2);
    }
    area.removeFromTop(margin / 2);
    bar = area.removeFromTop(h);
    for (auto* b : {&impl_->openButton, &impl_->playButton, &impl_->renameButton,
                    &impl_->duplicateButton, &impl_->deleteButton, &impl_->exportButton}) {
        b->setBounds(bar.removeFromLeft(bw));
        bar.removeFromLeft(margin / 2);
    }
    area.removeFromTop(margin);
    impl_->error.setBounds(area.removeFromBottom(static_cast<int>(theme.number("space.6"))));
    impl_->list.setBounds(area);

    const auto c = getLocalBounds().getCentre();
    impl_->emptyNewButton.setBounds(c.x - bw - (margin / 2), c.y + margin, bw + margin, h);
    impl_->emptyImportButton.setBounds(c.x + (margin / 2), c.y + margin, bw + margin, h);
}

}  // namespace ms::ui_juce
