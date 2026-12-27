#include "ms/ui_juce/library/LibraryView.h"

#include "library/ExportFile.h"

#include "ms/presentation/chrome/Chrome.h"
#include "ms/presentation/library/LibraryModel.h"
#include "ms/ui_juce/chrome/Chrome.h"
#include "ms/ui_juce/connections/Connections.h"
#include "ms/ui_juce/monitor/Monitor.h"
#include "ms/ui_juce/render/Render.h"
#include "ms/ui_juce/settings/Settings.h"

#include <algorithm>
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

using Mark = presentation::LibraryModel::Mark;

// The layout thumbnail (UX-LIB-02): a sunken well with page 1 drawn as flat marks in each
// control's colour, the canvas fitted inside with its aspect kept.
void thumbnail(juce::Graphics& g, const design::ResolvedTheme& t, juce::Rectangle<float> r,
               const presentation::LibraryModel::Item& item) {
    const float radius = t.number("radius.sm");
    g.setColour(col(t, "color.surface.sunken"));
    g.fillRoundedRectangle(r, radius);
    g.setColour(col(t, "color.border.default"));
    g.drawRoundedRectangle(r.reduced(0.5F), radius, t.number("stroke.hairline"));
    if (item.aspect <= 0) {
        return;
    }
    auto area = r.reduced(t.number("space.3"));
    area = area.getAspectRatio() > item.aspect
               ? area.withSizeKeepingCentre(area.getHeight() * item.aspect, area.getHeight())
               : area.withSizeKeepingCentre(area.getWidth(), area.getWidth() / item.aspect);
    const float gap = t.number("stroke.emphasis");  // keeps neighbouring marks apart
    for (const auto& m : item.thumbnail) {
        const juce::Rectangle<float> box{
            area.getX() + (m.rect.x * area.getWidth()), area.getY() + (m.rect.y * area.getHeight()),
            m.rect.width * area.getWidth(), m.rect.height * area.getHeight()};
        g.setColour(toColour(t.colour(m.colour)));
        if (m.shape == Mark::Shape::dot) {
            const float d = std::min(box.getWidth(), box.getHeight()) * 0.7F;
            g.fillEllipse(box.withSizeKeepingCentre(d, d));
        } else if (m.shape == Mark::Shape::bar) {
            const float w = t.number("stroke.emphasis") + 1.F;
            g.fillRect(box.getHeight() >= box.getWidth()
                           ? box.withSizeKeepingCentre(w, box.getHeight() - (2 * gap))
                           : box.withSizeKeepingCentre(box.getWidth() - (2 * gap), w));
        } else {
            g.fillRect(box.reduced(std::min(gap / 2, box.getWidth() / 4)));
        }
    }
}

// One project row (UX-LIB-02, -03): thumbnail, name with the BUILT-IN tag, meta and date lines,
// PLAY (perform), EDIT and "…" (the row menu); a tap elsewhere = edit, a right-click or long
// press = the menu.
class Row final : public juce::Component, private juce::Timer {
public:
    struct Hooks {
        std::function<void()> open;
        std::function<void()> play;
        std::function<void(juce::Component&)> menu;
    };
    Row(const design::ResolvedTheme& theme, Hooks hooks) : theme_(theme), hooks_(std::move(hooks)) {
        play_.setButtonText("PLAY");
        setLook(play_, "primary");
        play_.getProperties().set("ms.playIcon", true);
        setLook(edit_, "secondary");
        setLook(more_, "secondary");
        edit_.setButtonText("EDIT");
        more_.setButtonText(juce::String::fromUTF8("\xC2\xB7\xC2\xB7\xC2\xB7"));
        play_.onClick = [this] { hooks_.play(); };
        edit_.onClick = [this] { hooks_.open(); };
        more_.onClick = [this] { hooks_.menu(more_); };
        addAndMakeVisible(play_);
        addAndMakeVisible(edit_);
        addAndMakeVisible(more_);
    }
    void set(const presentation::LibraryModel::Item& item, bool highlighted) {
        item_ = item;
        highlighted_ = highlighted;
        repaint();
    }

    void paint(juce::Graphics& g) override {
        const auto& t = theme_;
        if (highlighted_) {
            g.setColour(col(t, "color.surface.raised"));
            g.fillRect(getLocalBounds().withTrimmedBottom(px(t, "stroke.hairline")));
        }
        g.setColour(col(t, "color.border.default"));
        g.fillRect(getLocalBounds().removeFromBottom(px(t, "stroke.hairline")));
        thumbnail(g, t, thumbRect().toFloat(), item_);

        auto text = textArea();
        const auto nameFont =
            toFont({t.number("type.size.xl"), presentation::FontWeight::semibold});
        const auto name = juce::String::fromUTF8(item_.name.c_str());
        auto nameRow = text.removeFromTop(px(t, "space.8"));
        const int nameW = std::min(nameRow.getWidth(), textWidth(nameFont, name));
        g.setColour(col(t, "color.text.primary"));
        g.setFont(nameFont);
        g.drawText(name, nameRow.removeFromLeft(nameW), juce::Justification::centredLeft, true);
        if (item_.builtIn) {
            nameRow.removeFromLeft(px(t, "space.3"));
            const auto tagFont = legendFont(t, "type.size.2xs");
            const auto tag = juce::String("BUILT-IN");
            const int tw = textWidth(tagFont, tag) + (2 * px(t, "space.1"));
            if (tw <= nameRow.getWidth()) {
                const auto box =
                    nameRow.removeFromLeft(tw).withSizeKeepingCentre(tw, px(t, "space.4") + 2);
                g.setColour(col(t, "color.border.control"));
                g.drawRect(box, px(t, "stroke.hairline"));
                g.setColour(col(t, "color.text.secondary"));
                g.setFont(tagFont);
                g.drawText(tag, box, juce::Justification::centred, false);
            }
        }
        text.removeFromTop(px(t, "space.1"));
        g.setFont(valueFont(t, "type.size.xs"));
        g.setColour(col(t, "color.text.secondary"));
        g.drawText(juce::String::fromUTF8(item_.meta.c_str()), text.removeFromTop(px(t, "space.6")),
                   juce::Justification::centredLeft, true);
        g.setColour(col(t, "color.text.tertiary"));
        g.drawText(juce::String::fromUTF8(item_.modified.c_str()).toUpperCase(),
                   text.removeFromTop(px(t, "space.6")), juce::Justification::centredLeft, true);
    }

    void resized() override {
        const auto& t = theme_;
        auto row = getLocalBounds().withSizeKeepingCentre(getWidth(),
                                                          px(t, "component.library.buttonHeight"));
        more_.setBounds(row.removeFromRight(px(t, "space.12")));
        row.removeFromRight(px(t, "space.6"));
        edit_.setBounds(row.removeFromRight(px(t, "component.library.thumbWidth") * 3 / 7));
        row.removeFromRight(px(t, "space.6"));
        play_.setBounds(row.removeFromRight(wide() ? px(t, "component.library.playWidth")
                                                   : px(t, "component.chrome.tabMinWidth")));
        buttonsX_ = play_.getX();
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
    // The full row look from the mockup's 1052 pt content width; narrower: smaller thumbnail
    // and PLAY.
    bool wide() const { return getWidth() >= 4 * px(theme_, "component.library.thumbWidth"); }
    juce::Rectangle<int> thumbRect() const {
        const auto& t = theme_;
        const int w = px(t, "component.library.thumbWidth") * (wide() ? 3 : 2) / 3;
        const int h = px(t, "component.library.thumbHeight") * (wide() ? 3 : 2) / 3;
        return getLocalBounds().withWidth(w).withSizeKeepingCentre(w, h).withX(0).translated(
            0, -px(t, "stroke.hairline") / 2);
    }
    juce::Rectangle<int> textArea() const {
        const auto thumb = thumbRect();
        const int x = thumb.getRight() + px(theme_, "space.6");
        const int h = px(theme_, "space.8") + px(theme_, "space.1") + (2 * px(theme_, "space.6"));
        return {x, (getHeight() - h) / 2, std::max(0, buttonsX_ - px(theme_, "space.6") - x), h};
    }
    void timerCallback() override {
        stopTimer();
        longPressed_ = true;
        hooks_.menu(*this);
    }

    const design::ResolvedTheme& theme_;
    Hooks hooks_;
    juce::TextButton play_, edit_, more_;
    presentation::LibraryModel::Item item_;
    int buttonsX_ = 0;
    bool highlighted_ = false;
    bool longPressed_ = false;
};

// The scrolled content: the rows, then a count line.
class List final : public juce::Component {
public:
    explicit List(const design::ResolvedTheme& theme) : theme_(theme) {}
    // NOLINTNEXTLINE(cppcoreguidelines-non-private-member-variables-in-classes,misc-non-private-member-variables-in-classes)
    std::vector<std::unique_ptr<Row>> rows;

    void layoutFor(int width) {
        const int h = px(theme_, "component.library.rowHeight");
        int y = 0;
        for (auto& r : rows) {
            r->setBounds(0, y, width, h);
            y += h;
        }
        footY_ = y;
        setSize(width, y + px(theme_, "space.12"));
    }

    void paint(juce::Graphics& g) override {
        g.setColour(col(theme_, "color.text.tertiary"));
        g.setFont(valueFont(theme_, "type.size.xs"));
        const auto n = static_cast<int>(rows.size());
        g.drawText(juce::String(n) + (n == 1 ? " PROJECT" : " PROJECTS") +
                       juce::String::fromUTF8(" \xC2\xB7 BUILT-INS ARE SEEDED ONCE; A DELETED "
                                              "ONE STAYS DELETED"),
                   getLocalBounds().withTop(footY_).withHeight(px(theme_, "space.12")),
                   juce::Justification::centredLeft, true);
    }

private:
    const design::ResolvedTheme& theme_;
    int footY_ = 0;
};

}  // namespace

struct LibraryView::Impl {
    Impl(LibraryView& o, UiDeps d)
        : owner(o), deps(d), model(d.facade), list(d.theme), connectionsButton(d.theme),
          vblank(&o, [this] { updatePill(); }) {
        setLook(newButton, "primary");
        setLook(importButton, "secondary");
        setLook(moreButton, "secondary");
        setLook(emptyNewButton, "primary");
        setLook(emptyImportButton, "secondary");
        add(newButton, "+  NEW PROJECT", [this] { newProject(); });
        add(importButton, "IMPORT", [this] { importFile(); });
        importButton.setVisible(!d.hosted);
        add(moreButton, "\xC2\xB7\xC2\xB7\xC2\xB7", [this] { moreMenu(); });
        connectionsButton.onClick = [this] {
            showConnections(deps.facade, deps.theme, connectionsButton);
        };
        if (!d.hosted) {  // no Connections or document pickers in a host
            owner.addAndMakeVisible(connectionsButton);
        }
        add(emptyNewButton, "NEW PROJECT", [this] { newProject(); });
        add(emptyImportButton, "IMPORT", [this] { importFile(); });
        emptyImportButton.setVisible(false);
        error.setColour(juce::Label::textColourId, col(d.theme, "color.state.warning"));
        owner.addAndMakeVisible(error);
        viewport.setViewedComponent(&list, false);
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

    // Once per frame: the status dot, port text and activity marks.
    void updatePill() {
        const auto& f = deps.facade;
        const auto state = presentation::linkState(f.inputStatus(), f.outputStatus());
        lamps.update(f.outputActivity(), f.inputActivity(),
                     juce::Time::getMillisecondCounterHiRes(),
                     static_cast<double>(deps.theme.number("motion.duration.activity")));
        const auto label = text(presentation::shortPortText(f.selectedInput(), f.selectedOutput()));
        const int before = connectionsButton.bestWidth();
        connectionsButton.set(presentation::linkColourToken(state), label, lamps.out(), lamps.in());
        const bool resize = connectionsButton.bestWidth() != before;
        if (resize) {
            owner.resized();
        }
    }

    bool isEmpty() const { return model.items().empty(); }

    void refresh() {
        model.refresh();
        const auto& items = model.items();
        while (list.rows.size() > items.size()) {
            list.rows.pop_back();
        }
        while (list.rows.size() < items.size()) {
            const auto i = list.rows.size();
            Row::Hooks h{[this, i] { open(i, application::Mode::edit); },
                         [this, i] { open(i, application::Mode::performance); },
                         [this, i](juce::Component& anchor) { cardMenu(i, anchor); }};
            list.addAndMakeVisible(
                *list.rows.emplace_back(std::make_unique<Row>(deps.theme, std::move(h))));
        }
        for (std::size_t i = 0; i < items.size(); ++i) {
            list.rows[i]->set(items[i], highlighted && items[i].id == *highlighted);
        }
        const auto empty = isEmpty();
        viewport.setVisible(!empty);
        emptyNewButton.setVisible(empty);
        emptyImportButton.setVisible(empty && !deps.hosted);
        error.setText(text(model.lastError().value_or("")), juce::dontSendNotification);
        owner.resized();
        owner.repaint();
    }

    // The error line above the list takes room only while it shows a message.
    void setError(const juce::String& message) {
        error.setText(message, juce::dontSendNotification);
        owner.resized();
    }

    void fail(const foundation::Error& e) {
        refresh();
        setError(text(e.message));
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
        if (const auto i = model.indexOf(id); i && *i < list.rows.size()) {
            const auto r = list.rows[*i]->getBounds();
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
        m.addItem("Restore built-in projects", [this] {
            if (const auto r = model.restoreBuiltins(); !r.ok()) {
                fail(r.error());
            } else {
                refresh();
            }
        });
        m.setLookAndFeel(&owner.getLookAndFeel());  // the plug-in's look, not the process default
        m.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(&moreButton));
    }

    // UX-LIB-03 card menu.
    void cardMenu(std::size_t index, juce::Component& anchor) {
        juce::PopupMenu m;
        m.addItem("Edit", [this, index] { open(index, application::Mode::edit); });
        m.addItem(juce::String::fromUTF8("Rename\xE2\x80\xA6"),
                  [this, index] { rename(index, ""); });
        m.addItem("Duplicate", [this, index] { duplicate(index); });
        if (!deps.hosted) {  // document pickers in an appex are untested
            m.addItem(juce::String::fromUTF8("Export\xE2\x80\xA6"),
                      [this, index] { exportAt(index); });
        }
        m.addSeparator();
        juce::PopupMenu::Item del(juce::String::fromUTF8("Delete\xE2\x80\xA6"));
        del.setColour(col(deps.theme, "palette.red.bright"));
        del.setAction([this, index] { confirmDelete(index); });
        m.addItem(std::move(del));
        m.setLookAndFeel(&owner.getLookAndFeel());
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

    void newProject() {
        const auto r = model.createUntitled();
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
        const auto id = model.items()[index].id;  // the list may be re-read before the dialog ends
        nameWindow = std::make_unique<juce::AlertWindow>("Rename project", problem,
                                                         juce::MessageBoxIconType::NoIcon, &owner);
        nameWindow->setLookAndFeel(&owner.getLookAndFeel());  // not the process default
        nameWindow->addTextEditor("name", current);
        nameWindow->addButton("Rename", 1, juce::KeyPress(juce::KeyPress::returnKey));
        nameWindow->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        auto* w = nameWindow.get();
        w->enterModalState(true, juce::ModalCallbackFunction::create([this, w, id](int result) {
                               // deleteWhenDismissed is false, so JUCE leaves the window on screen
                               // after exitModalState: hide it now and destroy it once this
                               // callback has returned.
                               const auto value = w->getTextEditorContents("name");
                               w->setVisible(false);
                               juce::MessageManager::callAsync([this, id, value, result] {
                                   nameWindow.reset();
                                   if (result != 1) {
                                       return;
                                   }
                                   const auto& items = model.items();
                                   const auto at = std::find_if(
                                       items.begin(), items.end(),
                                       [&id](const auto& item) { return item.id == id; });
                                   if (at == items.end()) {
                                       return;  // deleted meanwhile
                                   }
                                   const auto index = static_cast<std::size_t>(at - items.begin());
                                   const auto r = model.rename(index, value.toStdString());
                                   if (!r.ok()) {
                                       rename(index, text(r.error().message));
                                       return;
                                   }
                                   refresh();
                               });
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
                    setError("The file can't be read");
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
        exportProjectFile(model, index, chooser,
                          [this](const juce::String& message) { setError(message); });
    }

    bool key(const juce::KeyPress& k) {
        const auto cmd = juce::ModifierKeys::commandModifier;
        const auto shift = juce::ModifierKeys::shiftModifier;
        const auto alt = juce::ModifierKeys::altModifier;
        if (k == juce::KeyPress('n', cmd, 0)) {
            newProject();
        } else if (k == juce::KeyPress('o', cmd, 0) && !deps.hosted) {
            importFile();
        } else if (k == juce::KeyPress('k', cmd | shift, 0) && !deps.hosted) {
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
    List list;
    juce::Viewport viewport;
    juce::TextButton newButton, importButton, moreButton, emptyNewButton, emptyImportButton;
    LinkStatusButton connectionsButton;
    ActivityLamps lamps;
    juce::VBlankAttachment vblank;
    juce::Label error;
    std::optional<model::ProjectId> highlighted;
    juce::ScopedMessageBox confirmBox, notice;
    std::unique_ptr<juce::AlertWindow> nameWindow;
    std::unique_ptr<juce::FileChooser> chooser;
    foundation::Connection changed;
    bool reloadWaiting = false;
};

LibraryView::LibraryView(UiDeps deps) {
    // Assigned in the body, not the init list: Impl's constructor calls resized(), which must
    // find impl_ already constructed (null), not uninitialised.
    impl_ = std::make_unique<Impl>(*this, deps);
    setOpaque(true);
    setWantsKeyboardFocus(true);
    setSize(800, 600);
}

LibraryView::~LibraryView() = default;

bool LibraryView::keyPressed(const juce::KeyPress& k) { return impl_->key(k); }

void LibraryView::reload() {
    if (impl_->reloadWaiting) {
        return;
    }
    if (juce::Component::getCurrentlyModalComponent() == nullptr) {
        impl_->refresh();
        return;
    }
    impl_->reloadWaiting = true;
    juce::Timer::callAfterDelay(500, [safe = juce::Component::SafePointer<LibraryView>(this)] {
        if (safe != nullptr) {
            safe->impl_->reloadWaiting = false;
            safe->reload();
        }
    });
}

void LibraryView::paint(juce::Graphics& g) {
    if (!impl_) {
        return;
    }
    const auto& theme = impl_->deps.theme;
    g.fillAll(col(theme, "color.surface.base"));
    const auto frame = screenFrameOf(*this, theme, impl_->deps.hosted);
    const auto bar = toJuce(frame.topBar);
    g.setColour(col(theme, "color.text.primary"));
    g.setFont(toFont({theme.number("type.size.2xl"), presentation::FontWeight::semibold}));
    g.drawText("Projects", bar, juce::Justification::centredLeft, true);
    g.setColour(col(theme, "color.border.default"));  // the printed rule under the header
    g.fillRect(bar.getX(), bar.getBottom() + px(theme, "space.2"), bar.getWidth(),
               px(theme, "stroke.hairline"));
    if (impl_->isEmpty()) {  // UX-LIB-16
        const auto c = toJuce(frame.body).getCentre();
        const auto row = px(theme, "component.chrome.rowHeight");
        const auto w = px(theme, "component.chrome.emptyStateWidth");
        g.setColour(col(theme, "color.text.primary"));
        g.setFont(toFont({theme.number("type.size.xl"), presentation::FontWeight::semibold}));
        g.drawText("No projects yet", c.x - (w / 2), c.y - (2 * row), w, row,
                   juce::Justification::centred);
        g.setColour(col(theme, "color.text.secondary"));
        g.setFont(toFont({theme.number("type.size.md"), presentation::FontWeight::medium}));
        g.drawText(impl_->deps.hosted ? "Create a surface."
                                      : "Create a surface or import a .midisurface file.",
                   c.x - (w / 2), c.y - row, w, row, juce::Justification::centred);
    }
}

void LibraryView::resized() {
    if (!impl_) {
        return;  // Impl's constructor lays out before impl_ is set
    }
    const auto& t = impl_->deps.theme;
    const auto frame = screenFrameOf(*this, t, impl_->deps.hosted);
    const auto h = px(t, "component.chrome.stripControlHeight");
    const auto gap = px(t, "space.3");
    auto bar = toJuce(frame.topBar);
    bar = bar.withSizeKeepingCentre(bar.getWidth(), h);
    const auto fit = [&t, h](juce::TextButton& b) {
        return b.getBestWidthForHeight(h) + px(t, "space.4");
    };
    const auto place = [&](juce::Component& b, int w) {
        b.setBounds(bar.removeFromRight(w));
        bar.removeFromRight(gap);
    };
    const bool hosted = impl_->deps.hosted;
    place(impl_->newButton, fit(impl_->newButton));
    if (!hosted) {
        place(impl_->importButton, fit(impl_->importButton));
    }
    place(impl_->moreButton, h);
    bar.removeFromRight(gap);
    if (!hosted) {
        place(impl_->connectionsButton,
              std::min(impl_->connectionsButton.bestWidth(),
                       std::max(0, bar.getWidth() - px(t, "component.chrome.tabMinWidth"))));
    }

    auto body = toJuce(frame.body)
                    .withLeft(toJuce(frame.topBar).getX())
                    .withRight(toJuce(frame.topBar).getRight());
    body.setTop(toJuce(frame.topBar).getBottom() + px(t, "space.2") + px(t, "stroke.hairline"));
    impl_->error.setBounds(body.removeFromTop(impl_->error.getText().isEmpty() ? 0 : h));
    impl_->viewport.setBounds(body);
    impl_->list.layoutFor(body.getWidth());

    const auto c = toJuce(frame.body).getCentre();
    const auto bw = px(t, "component.chrome.tabMinWidth") + px(t, "space.12");
    impl_->emptyNewButton.setBounds(hosted ? c.x - (bw / 2) : c.x - bw - (gap / 2), c.y + gap, bw,
                                    h);
    impl_->emptyImportButton.setBounds(c.x + (gap / 2), c.y + gap, bw, h);
}

}  // namespace ms::ui_juce
