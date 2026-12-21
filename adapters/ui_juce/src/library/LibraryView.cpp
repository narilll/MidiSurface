#include "ms/ui_juce/library/LibraryView.h"

#include "ms/presentation/library/LibraryModel.h"
#include "ms/ui_juce/connections/Connections.h"
#include "ms/ui_juce/render/Render.h"

namespace ms::ui_juce {

namespace {
constexpr int kRowHeight = 44;
constexpr int kMargin = 12;
constexpr int kButtonHeight = 36;
}  // namespace

struct LibraryView::Impl final : juce::ListBoxModel {
    Impl(LibraryView& o, UiDeps d) : owner(o), deps(d), model(d.facade) {
        list.setModel(this);
        list.setRowHeight(kRowHeight);
        list.setColour(juce::ListBox::backgroundColourId,
                       toColour(d.theme.colour("color.surface.base")));
        owner.addAndMakeVisible(list);
        add(newButton, "New", [this] { newProject(); });
        add(openButton, "Open", [this] { openSelected(application::Mode::edit); });
        add(playButton, "Play", [this] { openSelected(application::Mode::performance); });
        add(deleteButton, "Delete", [this] { confirmDelete(); });
        add(connectionsButton, "Connections",
            [this] { showConnections(deps.facade, deps.theme, connectionsButton); });
        error.setColour(juce::Label::textColourId, toColour(d.theme.slot("amber").base));
        owner.addAndMakeVisible(error);
        model.refresh();
        list.updateContent();
    }

    void add(juce::TextButton& b, const char* text, std::function<void()> fn) {
        b.setButtonText(text);
        b.setColour(juce::TextButton::buttonColourId,
                    toColour(deps.theme.colour("color.surface.raised")));
        b.setColour(juce::TextButton::textColourOffId,
                    toColour(deps.theme.colour("color.text.primary")));
        b.onClick = std::move(fn);
        owner.addAndMakeVisible(b);
    }

    void refresh() {
        model.refresh();
        list.updateContent();
        list.repaint();
        error.setText(model.lastError().value_or(""), juce::dontSendNotification);
    }

    void report(const foundation::Result<void>& r) {
        refresh();
        if (!r.ok()) {
            error.setText(juce::String::fromUTF8(r.error().message.c_str()),
                          juce::dontSendNotification);
        }
    }

    void newProject() {
        report(model.create("Project " + std::to_string(model.items().size() + 1)));
        const auto last = static_cast<int>(model.items().size()) - 1;
        if (last >= 0) {
            list.selectRow(last);
        }
    }

    // Open runs after `report` because a mode change replaces this view.
    void openSelected(application::Mode target) {
        const auto row = list.getSelectedRow();
        if (row >= 0) {
            report(model.open(static_cast<std::size_t>(row), target));
        }
    }

    void confirmDelete() {
        const auto row = list.getSelectedRow();
        if (row < 0 || static_cast<std::size_t>(row) >= model.items().size()) {
            return;
        }
        const auto name =
            juce::String::fromUTF8(model.items()[static_cast<std::size_t>(row)].name.c_str());
        const auto index = static_cast<std::size_t>(row);
        confirmBox = juce::AlertWindow::showScopedAsync(
            juce::MessageBoxOptions()
                .withIconType(juce::MessageBoxIconType::WarningIcon)
                .withTitle("Delete project")
                .withMessage("Delete \"" + name + "\"? This cannot be undone.")
                .withButton("Delete", 1)
                .withButton("Cancel", 0)
                .withAssociatedComponent(&owner),
            [this, index](int result) {
                if (result == 1) {
                    report(model.remove(index));
                }
            });
    }

    // ListBoxModel
    int getNumRows() override { return static_cast<int>(model.items().size()); }

    void paintListBoxItem(int row, juce::Graphics& g, int width, int height,
                          bool selected) override {
        if (row < 0 || static_cast<std::size_t>(row) >= model.items().size()) {
            return;
        }
        const auto& item = model.items()[static_cast<std::size_t>(row)];
        if (selected) {
            g.fillAll(toColour(deps.theme.colour("color.surface.raised")));
        }
        g.setColour(toColour(deps.theme.colour("color.text.primary")));
        g.setFont(juce::FontOptions(16.F));
        g.drawText(juce::String::fromUTF8(item.name.c_str()), kMargin, 0, width / 2, height,
                   juce::Justification::centredLeft, true);
        g.setColour(toColour(deps.theme.colour("color.text.secondary")));
        g.setFont(juce::FontOptions(13.F));
        g.drawText(juce::String::fromUTF8(item.modified.c_str()), width / 2, 0, width / 2 - kMargin,
                   height, juce::Justification::centredRight, true);
    }

    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override {
        list.selectRow(row);
        openSelected(application::Mode::edit);
    }

    LibraryView& owner;
    UiDeps deps;
    presentation::LibraryModel model;
    juce::ListBox list;
    juce::TextButton newButton, openButton, playButton, deleteButton, connectionsButton;
    juce::Label error;
    juce::ScopedMessageBox confirmBox;
};

LibraryView::LibraryView(UiDeps deps) : impl_(std::make_unique<Impl>(*this, deps)) {
    setOpaque(true);
    setSize(800, 600);
}

LibraryView::~LibraryView() { impl_->list.setModel(nullptr); }

void LibraryView::paint(juce::Graphics& g) {
    g.fillAll(toColour(impl_->deps.theme.colour("color.surface.base")));
}

void LibraryView::resized() {
    auto area = getLocalBounds().reduced(kMargin);
    auto bar = area.removeFromTop(kButtonHeight);
    for (auto* b :
         {&impl_->newButton, &impl_->openButton, &impl_->playButton, &impl_->deleteButton}) {
        b->setBounds(bar.removeFromLeft(96));
        bar.removeFromLeft(kMargin / 2);
    }
    impl_->connectionsButton.setBounds(bar.removeFromRight(120));
    area.removeFromTop(kMargin);
    impl_->error.setBounds(area.removeFromBottom(24));
    impl_->list.setBounds(area);
}

}  // namespace ms::ui_juce
