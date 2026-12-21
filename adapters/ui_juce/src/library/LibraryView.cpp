#include "ms/ui_juce/library/LibraryView.h"

#include "library/ExportFile.h"

#include "ms/presentation/chrome/Chrome.h"
#include "ms/presentation/library/LibraryModel.h"
#include "ms/ui_juce/chrome/Chrome.h"
#include "ms/ui_juce/connections/Connections.h"
#include "ms/ui_juce/monitor/Monitor.h"
#include "ms/ui_juce/render/Render.h"
#include "ms/ui_juce/settings/Settings.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ms::ui_juce {

namespace {
constexpr int kMaxIssueLines = 100;  // UX-LIB-13

juce::String text(const std::string& s) { return juce::String::fromUTF8(s.c_str()); }

int px(const design::ResolvedTheme& t, const char* token) {
    return juce::roundToInt(t.number(token));
}
juce::Colour col(const design::ResolvedTheme& t, const char* token) {
    return toColour(t.colour(token));
}

// Height of a project card (and of the New project tile): thumbnail, name, date, buttons.
int cardHeight(const design::ResolvedTheme& t) {
    return px(t, "component.chrome.cardThumbHeight") + px(t, "space.3") + px(t, "space.6") +
           px(t, "space.6") + px(t, "space.3") + px(t, "component.chrome.rowHeight") +
           px(t, "space.4");
}

// Grid dots of the neutral surface thumbnail (no project is loaded to draw a real preview).
void thumbnail(juce::Graphics& g, const design::ResolvedTheme& t, juce::Rectangle<float> r) {
    g.setColour(col(t, "color.surface.sunken"));
    g.fillRect(r);
    g.setColour(col(t, "color.border.subtle"));
    const float step = t.number("space.4");
    for (float y = r.getY() + step; y < r.getBottom(); y += step) {
        for (float x = r.getX() + step; x < r.getRight(); x += step) {
            g.fillRect(x, y, 1.F, 1.F);
        }
    }
}

// One project card (UX-LIB-02, -03): tap = edit, Play = perform, "…" / right-click / long press
// = the card menu.
class Card final : public juce::Component, private juce::Timer {
public:
    struct Hooks {
        std::function<void()> open;
        std::function<void()> play;
        std::function<void(juce::Component&)> menu;
    };
    Card(const design::ResolvedTheme& theme, Hooks hooks)
        : theme_(theme), hooks_(std::move(hooks)) {
        play_.setButtonText(juce::String::fromUTF8("\xE2\x96\xBA  Play"));
        setLook(play_, "tinted", "radius.lg");
        setLook(more_, "secondary", "radius.lg");
        more_.setButtonText(juce::String::fromUTF8("\xE2\x80\xA6"));
        play_.onClick = [this] { hooks_.play(); };
        more_.onClick = [this] { hooks_.menu(more_); };
        addAndMakeVisible(play_);
        addAndMakeVisible(more_);
    }
    void set(const presentation::LibraryModel::Item& item, bool highlighted) {
        name_ = text(item.name);
        modified_ = text(item.modified);
        highlighted_ = highlighted;
        repaint();
    }

    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(0.5F);
        const float radius = theme_.number("component.chrome.panelRadius");
        g.setColour(col(theme_, "color.surface.raised"));
        g.fillRoundedRectangle(r, radius);
        {
            const juce::Graphics::ScopedSaveState s(g);
            juce::Path clip;
            clip.addRoundedRectangle(r.getX(), r.getY(), r.getWidth(),
                                     theme_.number("component.chrome.cardThumbHeight"), radius,
                                     radius, true, true, false, false);
            g.reduceClipRegion(clip);
            thumbnail(g, theme_, r.withHeight(theme_.number("component.chrome.cardThumbHeight")));
        }
        g.setColour(col(theme_, highlighted_ ? "color.accent.default" : "color.border.subtle"));
        g.drawRoundedRectangle(r, radius,
                               theme_.number(highlighted_ ? "stroke.emphasis" : "stroke.hairline"));
        auto body = textArea();
        g.setColour(col(theme_, "color.text.primary"));
        g.setFont(juce::FontOptions(theme_.number("type.size.lg"), juce::Font::bold));
        g.drawText(name_, body.removeFromTop(px(theme_, "space.6")),
                   juce::Justification::centredLeft, true);
        g.setColour(col(theme_, "color.text.secondary"));
        g.setFont(juce::FontOptions(theme_.number("type.size.sm")));
        g.drawText(modified_, body.removeFromTop(px(theme_, "space.6")),
                   juce::Justification::centredLeft, true);
    }

    void resized() override {
        auto row =
            getLocalBounds()
                .reduced(px(theme_, "space.4"), 0)
                .removeFromBottom(px(theme_, "component.chrome.rowHeight") + px(theme_, "space.4"))
                .withTrimmedBottom(px(theme_, "space.4"));
        more_.setBounds(row.removeFromRight(row.getHeight()));
        row.removeFromRight(px(theme_, "space.2"));
        play_.setBounds(row);
    }

    void mouseDown(const juce::MouseEvent& e) override {
        longPressed_ = false;
        if (e.mods.isPopupMenu()) {
            longPressed_ = true;
            hooks_.menu(*this);
        } else if (e.source.isTouch()) {
            startTimer(px(theme_, "motion.duration.longPress"));
        }
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (e.getDistanceFromDragStart() > px(theme_, "space.2")) {
            stopTimer();
            longPressed_ = true;  // a scroll, not a tap
        }
    }
    void mouseUp(const juce::MouseEvent& /*event*/) override {
        stopTimer();
        if (!longPressed_) {
            hooks_.open();
        }
    }

private:
    juce::Rectangle<int> textArea() const {
        return getLocalBounds()
            .reduced(px(theme_, "space.4"), 0)
            .withTrimmedTop(px(theme_, "component.chrome.cardThumbHeight") + px(theme_, "space.3"));
    }
    void timerCallback() override {
        stopTimer();
        longPressed_ = true;
        hooks_.menu(*this);
    }

    const design::ResolvedTheme& theme_;
    Hooks hooks_;
    juce::TextButton play_, more_;
    juce::String name_, modified_;
    bool highlighted_ = false;
    bool longPressed_ = false;
};

// The dashed "New project" tile at the end of the grid.
class NewTile final : public juce::Component {
public:
    NewTile(const design::ResolvedTheme& theme, std::function<void()> onTap)
        : theme_(theme), onTap_(std::move(onTap)) {}
    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(1.F);
        juce::Path outline;
        outline.addRoundedRectangle(r, theme_.number("component.chrome.panelRadius"));
        juce::Path dashed;
        const std::array<float, 2> dashes{theme_.number("space.2"), theme_.number("space.1")};
        juce::PathStrokeType(theme_.number("stroke.emphasis"))
            .createDashedStroke(dashed, outline, dashes.data(), 2);
        g.setColour(col(theme_, "color.border.default"));
        g.fillPath(dashed);
        const auto c = getLocalBounds().getCentre();
        const auto row = px(theme_, "space.8");
        g.setColour(col(theme_, "color.accent.default"));
        g.setFont(juce::FontOptions(theme_.number("type.size.3xl")));
        g.drawText("+", getLocalBounds().withHeight(row).withCentre({c.x, c.y - (row / 2)}),
                   juce::Justification::centred);
        g.setColour(col(theme_, "color.text.secondary"));
        g.setFont(juce::FontOptions(theme_.number("type.size.md")));
        g.drawText("New project",
                   getLocalBounds().withHeight(row).withCentre({c.x, c.y + (row / 2)}),
                   juce::Justification::centred);
    }
    void mouseUp(const juce::MouseEvent& e) override {
        if (getLocalBounds().contains(e.getPosition())) {
            onTap_();
        }
    }

private:
    const design::ResolvedTheme& theme_;
    std::function<void()> onTap_;
};

// The scrolled content: cards, the New project tile and the hint line under them.
class Grid final : public juce::Component {
public:
    explicit Grid(const design::ResolvedTheme& theme) : theme_(theme) {}
    // NOLINTNEXTLINE(cppcoreguidelines-non-private-member-variables-in-classes,misc-non-private-member-variables-in-classes)
    std::vector<std::unique_ptr<Card>> cards;
    // NOLINTNEXTLINE(cppcoreguidelines-non-private-member-variables-in-classes,misc-non-private-member-variables-in-classes)
    std::unique_ptr<NewTile> tile;

    void layoutFor(int width) {
        const auto grid = presentation::cardGrid(static_cast<float>(width), theme_);
        const auto h = cardHeight(theme_);
        const auto w = static_cast<int>(grid.cardWidth);
        const auto gap = static_cast<int>(grid.gap);
        std::size_t i = 0;
        const auto place = [&](juce::Component& c) {
            const auto column = static_cast<int>(i % grid.columns);
            const auto row = static_cast<int>(i / grid.columns);
            c.setBounds(column * (w + gap), row * (h + gap), w, h);
            ++i;
        };
        for (auto& c : cards) {
            place(*c);
        }
        place(*tile);
        const auto rows = static_cast<int>((i + grid.columns - 1) / grid.columns);
        hintY_ = (rows * (h + gap));
        setSize(width, hintY_ + px(theme_, "space.8"));
    }

    void paint(juce::Graphics& g) override {
        g.setColour(col(theme_, "color.text.tertiary"));
        g.setFont(juce::FontOptions(theme_.number("type.size.sm")));
        g.drawText("Tap a card to edit it. Play opens it straight in performance mode.",
                   getLocalBounds().withTop(hintY_), juce::Justification::centredLeft, true);
    }

private:
    const design::ResolvedTheme& theme_;
    int hintY_ = 0;
};

}  // namespace

struct LibraryView::Impl {
    Impl(LibraryView& o, UiDeps d) : owner(o), deps(d), model(d.facade), grid(d.theme) {
        setLook(newButton, "primary");
        setLook(importButton, "secondary");
        setLook(moreButton, "secondary");
        setLook(connectionsButton, "secondary");
        setLook(emptyNewButton, "primary");
        setLook(emptyImportButton, "secondary");
        add(newButton, "+  New project", [this] { newMenu(newButton); });
        add(importButton, "Import\xE2\x80\xA6", [this] { importFile(); });
        add(moreButton, "\xE2\x80\xA6", [this] { moreMenu(); });
        add(connectionsButton, "Connections",
            [this] { showConnections(deps.facade, deps.theme, connectionsButton); });
        add(emptyNewButton, "New project", [this] { newMenu(emptyNewButton); });
        add(emptyImportButton, "Import\xE2\x80\xA6", [this] { importFile(); });
        error.setColour(juce::Label::textColourId, col(d.theme, "color.state.warning"));
        owner.addAndMakeVisible(error);
        grid.tile = std::make_unique<NewTile>(d.theme, [this] { newMenu(*grid.tile); });
        grid.addAndMakeVisible(*grid.tile);
        viewport.setViewedComponent(&grid, false);
        viewport.setScrollBarsShown(true, false);
        viewport.setScrollBarThickness(px(d.theme, "space.1"));
        owner.addAndMakeVisible(viewport);
        changed = d.facade.changed.connect([this] { updatePill(); });
        updatePill();
        refresh();
    }

    void add(juce::TextButton& b, const char* label, std::function<void()> fn) {
        b.setButtonText(juce::String::fromUTF8(label));
        b.onClick = std::move(fn);
        owner.addAndMakeVisible(b);
    }

    void updatePill() {
        const auto& f = deps.facade;
        const auto state = presentation::linkState(f.inputStatus(), f.outputStatus());
        setDot(connectionsButton, presentation::linkColourToken(state));
        auto label = juce::String("Connections");
        if (state == presentation::LinkState::connected) {
            label << juce::String::fromUTF8(" \xC2\xB7 ")
                  << text(presentation::shortPortText(f.selectedInput(), f.selectedOutput()));
        }
        if (label != connectionsButton.getButtonText()) {
            connectionsButton.setButtonText(label);
            owner.resized();
        }
    }

    bool isEmpty() const { return model.items().empty(); }

    void refresh() {
        model.refresh();
        const auto& items = model.items();
        while (grid.cards.size() > items.size()) {
            grid.cards.pop_back();
        }
        while (grid.cards.size() < items.size()) {
            const auto i = grid.cards.size();
            Card::Hooks h{[this, i] { open(i, application::Mode::edit); },
                          [this, i] { open(i, application::Mode::performance); },
                          [this, i](juce::Component& anchor) { cardMenu(i, anchor); }};
            grid.addAndMakeVisible(
                *grid.cards.emplace_back(std::make_unique<Card>(deps.theme, std::move(h))));
        }
        for (std::size_t i = 0; i < items.size(); ++i) {
            grid.cards[i]->set(items[i], highlighted && items[i].id == *highlighted);
        }
        const auto empty = isEmpty();
        viewport.setVisible(!empty);
        emptyNewButton.setVisible(empty);
        emptyImportButton.setVisible(empty);
        error.setText(text(model.lastError().value_or("")), juce::dontSendNotification);
        owner.resized();
        owner.repaint();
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

    // UX-LIB-09: the new or imported card is highlighted and scrolled into view.
    void highlight(const model::ProjectId& id) {
        highlighted = id;
        refresh();
        if (const auto i = model.indexOf(id); i && *i < grid.cards.size()) {
            const auto r = grid.cards[*i]->getBounds();
            if (r.getBottom() > viewport.getViewPositionY() + viewport.getHeight() ||
                r.getY() < viewport.getViewPositionY()) {
                viewport.setViewPosition(0, r.getY());
            }
        }
    }

    void moreMenu() {
        juce::PopupMenu m;
        m.addItem("Monitor", [this] { showMonitor(deps, moreButton); });
        m.addItem("Settings", [this] { showSettings(deps, moreButton); });
        m.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(&moreButton));
    }

    // UX-LIB-03 card menu.
    void cardMenu(std::size_t index, juce::Component& anchor) {
        juce::PopupMenu m;
        m.addItem("Edit", [this, index] { open(index, application::Mode::edit); });
        m.addItem(juce::String::fromUTF8("Rename\xE2\x80\xA6"),
                  [this, index] { rename(index, ""); });
        m.addItem("Duplicate", [this, index] { duplicate(index); });
        m.addItem(juce::String::fromUTF8("Export\xE2\x80\xA6"), [this, index] { exportAt(index); });
        m.addSeparator();
        juce::PopupMenu::Item del(juce::String::fromUTF8("Delete\xE2\x80\xA6"));
        del.setColour(col(deps.theme, "palette.red.bright"));
        del.setAction([this, index] { confirmDelete(index); });
        m.addItem(std::move(del));
        m.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(&anchor));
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

    // UX-LIB-05 new-project menu: one row per template.
    void newMenu(juce::Component& anchor) {
        juce::PopupMenu m;
        const auto& choices = presentation::LibraryModel::templateChoices();
        for (std::size_t i = 0; i < choices.size(); ++i) {
            m.addItem(choices[i].label, [this, i] { newProject(i); });
        }
        m.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(&anchor));
    }

    void newProject(std::size_t choice = 0) {
        const auto r = model.createFromTemplate(choice);
        if (r.ok()) {
            highlight(r.value());
        } else {
            fail(r.error());
        }
    }

    // Open runs after `report` because a mode change replaces this view.
    void open(std::size_t index, application::Mode target) {
        const auto r = model.open(index, target);
        if (!r.ok()) {
            showError("This project can't be opened", r.error());  // UX-LIB-15
        }
        report(r);
    }

    // UX-LIB-06: a name dialog; on a rejected name it opens again with the model's message.
    void rename(std::size_t index, const juce::String& problem) {
        if (index >= model.items().size()) {
            return;
        }
        const auto current = text(model.items()[index].name);
        nameWindow = std::make_unique<juce::AlertWindow>("Rename project", problem,
                                                         juce::MessageBoxIconType::NoIcon, &owner);
        nameWindow->addTextEditor("name", current);
        nameWindow->addButton("Rename", 1, juce::KeyPress(juce::KeyPress::returnKey));
        nameWindow->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        auto* w = nameWindow.get();
        w->enterModalState(
            true, juce::ModalCallbackFunction::create([this, w, index](int result) {
                const auto value = w->getTextEditorContents("name");
                if (result != 1) {
                    return;
                }
                const auto r = model.rename(index, value.toStdString());
                if (!r.ok()) {
                    juce::MessageManager::callAsync(
                        [this, index, msg = r.error().message] { rename(index, text(msg)); });
                    return;
                }
                refresh();
            }),
            false);
    }

    void duplicate(std::size_t index) {
        const auto r = model.duplicate(index);
        if (r.ok()) {
            highlight(r.value());
        } else {
            fail(r.error());
        }
    }

    void confirmDelete(std::size_t index) {  // UX-LIB-08
        if (index >= model.items().size()) {
            return;
        }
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
            highlight(r.value().id);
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

    void exportAt(std::size_t index) {  // UX-LIB-14
        exportProjectFile(model, index, chooser, [this](const juce::String& message) {
            error.setText(message, juce::dontSendNotification);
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
            showMonitor(deps, moreButton);
        } else if (k == juce::KeyPress(',', cmd, 0)) {
            showSettings(deps, moreButton);
        } else {
            return false;
        }
        return true;
    }

    LibraryView& owner;
    UiDeps deps;
    presentation::LibraryModel model;
    Grid grid;
    juce::Viewport viewport;
    juce::TextButton newButton, importButton, moreButton, connectionsButton, emptyNewButton,
        emptyImportButton;
    juce::Label error;
    std::optional<model::ProjectId> highlighted;
    juce::ScopedMessageBox confirmBox, notice;
    std::unique_ptr<juce::AlertWindow> nameWindow;
    std::unique_ptr<juce::FileChooser> chooser;
    foundation::Connection changed;
};

LibraryView::LibraryView(UiDeps deps) : impl_(std::make_unique<Impl>(*this, deps)) {
    setOpaque(true);
    setWantsKeyboardFocus(true);
    setSize(800, 600);
}

LibraryView::~LibraryView() = default;

bool LibraryView::keyPressed(const juce::KeyPress& k) { return impl_->key(k); }

void LibraryView::paint(juce::Graphics& g) {
    if (!impl_) {
        return;
    }
    const auto& theme = impl_->deps.theme;
    g.fillAll(col(theme, "color.surface.base"));
    const auto frame = screenFrameOf(*this, theme);
    g.setColour(col(theme, "color.text.primary"));
    g.setFont(juce::FontOptions(theme.number("type.size.2xl"), juce::Font::bold));
    g.drawText("Projects", toJuce(frame.topBar), juce::Justification::centredLeft, true);
    if (impl_->isEmpty()) {  // UX-LIB-16
        const auto c = toJuce(frame.body).getCentre();
        const auto row = px(theme, "component.chrome.rowHeight");
        const auto w = px(theme, "component.chrome.emptyStateWidth");
        g.setColour(col(theme, "color.text.primary"));
        g.setFont(juce::FontOptions(theme.number("type.size.lg")));
        g.drawText("No projects yet", c.x - (w / 2), c.y - (2 * row), w, row,
                   juce::Justification::centred);
        g.setColour(col(theme, "color.text.secondary"));
        g.setFont(juce::FontOptions(theme.number("type.size.md")));
        g.drawText("Create a surface or import a .midisurface file.", c.x - (w / 2), c.y - row, w,
                   row, juce::Justification::centred);
    }
}

void LibraryView::resized() {
    if (!impl_) {
        return;  // Impl's constructor lays out before impl_ is set
    }
    const auto& t = impl_->deps.theme;
    const auto frame = screenFrameOf(*this, t);
    const auto h = px(t, "component.chrome.rowHeight");
    const auto gap = px(t, "space.3");
    auto bar = toJuce(frame.topBar);
    bar = bar.withSizeKeepingCentre(bar.getWidth(), h);
    const auto fit = [&t, h](juce::TextButton& b) {
        return b.getBestWidthForHeight(h) + px(t, "space.2");
    };
    const auto place = [&](juce::TextButton& b, int w) {
        b.setBounds(bar.removeFromRight(w));
        bar.removeFromRight(gap);
    };
    place(impl_->newButton, fit(impl_->newButton));
    place(impl_->importButton, fit(impl_->importButton));
    place(impl_->moreButton, h);
    place(impl_->connectionsButton, fit(impl_->connectionsButton) +
                                        px(t, "component.chrome.statusDotDiameter") +
                                        px(t, "space.2"));

    auto body = toJuce(frame.body)
                    .withLeft(toJuce(frame.topBar).getX())
                    .withRight(toJuce(frame.topBar).getRight());
    impl_->error.setBounds(body.removeFromTop(px(t, "space.6")));
    body.removeFromTop(px(t, "space.2"));
    impl_->viewport.setBounds(body);
    impl_->grid.layoutFor(body.getWidth());

    const auto c = toJuce(frame.body).getCentre();
    const auto bw = px(t, "component.chrome.tabMinWidth") + px(t, "space.12");
    impl_->emptyNewButton.setBounds(c.x - bw - (gap / 2), c.y + gap, bw, h);
    impl_->emptyImportButton.setBounds(c.x + (gap / 2), c.y + gap, bw, h);
}

}  // namespace ms::ui_juce
