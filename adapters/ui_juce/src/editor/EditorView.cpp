#include "ms/ui_juce/editor/EditorView.h"

#include "ms/presentation/editor/BindingEditorModel.h"
#include "ms/presentation/editor/EditorCanvasModel.h"
#include "ms/presentation/editor/EditorRules.h"
#include "ms/presentation/editor/InspectorModel.h"
#include "ms/ui_juce/connections/Connections.h"
#include "ms/ui_juce/render/Render.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ms::ui_juce {
namespace {

namespace pres = presentation;
using Field = pres::InspectorModel::Field;

constexpr int kToolbarHeight = 44;
constexpr int kPaletteWidth = 132;
constexpr int kPanelWidth = 340;
constexpr int kRowHeight = 28;

juce::Colour col(const design::ResolvedTheme& t, const char* token) {
    return toColour(t.colour(token));
}

void styleEditor(juce::TextEditor& e, const design::ResolvedTheme& t) {
    e.setColour(juce::TextEditor::backgroundColourId, col(t, "color.surface.raised"));
    e.setColour(juce::TextEditor::textColourId, col(t, "color.text.primary"));
    e.setColour(juce::TextEditor::outlineColourId, col(t, "color.text.secondary").withAlpha(0.4F));
    e.setColour(juce::TextEditor::focusedOutlineColourId, col(t, "palette.amber.base"));
}

void styleCombo(juce::ComboBox& c, const design::ResolvedTheme& t) {
    c.setColour(juce::ComboBox::backgroundColourId, col(t, "color.surface.raised"));
    c.setColour(juce::ComboBox::textColourId, col(t, "color.text.primary"));
    c.setColour(juce::ComboBox::arrowColourId, col(t, "color.text.secondary"));
    c.setColour(juce::ComboBox::outlineColourId, col(t, "color.text.secondary").withAlpha(0.4F));
}

void styleLabel(juce::Label& l, const design::ResolvedTheme& t, const char* token) {
    l.setColour(juce::Label::textColourId, col(t, token));
}

void styleButton(juce::TextButton& b, const design::ResolvedTheme& t) {
    b.setColour(juce::TextButton::buttonColourId, col(t, "color.surface.raised"));
    b.setColour(juce::TextButton::buttonOnColourId, col(t, "palette.amber.dim"));
    b.setColour(juce::TextButton::textColourOffId, col(t, "color.text.primary"));
    b.setColour(juce::TextButton::textColourOnId, col(t, "color.text.primary"));
}

// Canvas: the scene painted by renderScene plus the selection overlay and grid dots.
class Canvas final : public juce::Component {
public:
    Canvas(pres::EditorCanvasModel& model, const foundation::Clock& clock,
           const design::ResolvedTheme& theme)
        : model_(model), clock_(clock), theme_(theme), vblank_(this, [this] {
              if (model_.onFrame()) {
                  repaint();
              }
          }) {}

    void resized() override {
        model_.setViewport({static_cast<float>(getWidth()), static_cast<float>(getHeight())});
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(col(theme_, "color.surface.chrome"));
        renderScene(g, model_.scene());
        const auto& o = model_.overlay();
        const auto accent = col(theme_, "palette.amber.base");
        if (o.gridStep >= 4.F) {
            g.setColour(col(theme_, "color.text.secondary").withAlpha(0.35F));
            for (float y = o.canvasRect.y; y <= o.canvasRect.bottom(); y += o.gridStep) {
                for (float x = o.canvasRect.x; x <= o.canvasRect.right(); x += o.gridStep) {
                    g.fillRect(x - 0.5F, y - 0.5F, 1.F, 1.F);
                }
            }
        }
        if (o.selection) {
            g.setColour(accent);
            g.drawRect(toRect(*o.selection), 1.5F);
            if (o.handlesVisible) {
                for (const auto& h : o.handles) {
                    g.setColour(col(theme_, "color.surface.base"));
                    g.fillRect(toRect(h));
                    g.setColour(accent);
                    g.drawRect(toRect(h), 1.F);
                }
            }
        }
    }

    void mouseDown(const juce::MouseEvent& e) override {
        if (auto* p = findParentComponentOfClass<EditorView>()) {
            p->grabKeyboardFocus();
        }
        send(e, control_engine::PointerPhase::down);
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        send(e, control_engine::PointerPhase::move);
    }
    void mouseUp(const juce::MouseEvent& e) override { send(e, control_engine::PointerPhase::up); }

private:
    static juce::Rectangle<float> toRect(const foundation::Rect& r) {
        return {r.x, r.y, r.width, r.height};
    }

    void send(const juce::MouseEvent& e, control_engine::PointerPhase phase) {
        pres::PointerInput in;
        in.id = static_cast<control_engine::PointerId>(e.source.getIndex());
        in.phase = phase;
        in.position = {e.position.x, e.position.y};
        in.time = clock_.now();
        in.kind = e.source.isTouch() ? control_engine::PointerKind::touch
                  : e.source.isPen() ? control_engine::PointerKind::pen
                                     : control_engine::PointerKind::mouse;
        in.modifiers = {e.mods.isShiftDown(), e.mods.isAltDown(), e.mods.isCommandDown(),
                        e.mods.isCtrlDown()};
        model_.pointer(in);
        repaint();
    }

    pres::EditorCanvasModel& model_;
    const foundation::Clock& clock_;
    const design::ResolvedTheme& theme_;
    juce::VBlankAttachment vblank_;
};

// Inspector fields and binding rows of the selection, rebuilt as a whole by the owner.
class RightPanel final : public juce::Component {
public:
    struct Hooks {
        std::function<foundation::Result<void>(const std::string&, const std::string&)> setField;
        std::function<foundation::Result<void>(std::size_t, const pres::BindingEditorModel::Row&)>
            updateRow;
        std::function<foundation::Result<void>()> addRow;
        std::function<foundation::Result<void>(std::size_t)> removeRow;
        std::function<void(const std::string&)> error;  // "" clears
        std::function<void()> changed;                  // request a rebuild
    };

    RightPanel(const design::ResolvedTheme& theme, Hooks hooks, std::vector<Field> fields,
               std::vector<pres::BindingEditorModel::Row> rows, std::vector<std::string> sources,
               std::string error, bool hasSelection)
        : theme_(theme), hooks_(std::move(hooks)), sources_(std::move(sources)) {
        int y = 8;
        if (!hasSelection) {
            header("Nothing selected", y);
        } else {
            header("Inspector", y);
            for (const auto& f : fields) {
                addField(f, y);
            }
            y += 8;
            header("Bindings", y);
            for (std::size_t i = 0; i < rows.size(); ++i) {
                addBindingRow(i, rows[i], y);
            }
            auto& add = *buttons_.emplace_back(std::make_unique<juce::TextButton>("Add binding"));
            styleButton(add, theme_);
            add.setBounds(8, y, 120, 26);
            add.onClick = [this] { report(hooks_.addRow()); };
            addAndMakeVisible(add);
            y += 34;
        }
        if (!error.empty()) {
            auto& l = *labels_.emplace_back(std::make_unique<juce::Label>());
            styleLabel(l, theme_, "palette.amber.base");
            l.setText(error, juce::dontSendNotification);
            l.setBounds(8, y, kPanelWidth - 36, 40);
            l.setMinimumHorizontalScale(1.F);
            addAndMakeVisible(l);
            y += 44;
        }
        setSize(kPanelWidth - 20, y + 8);
    }

    ~RightPanel() override { dead_ = true; }

    // The focused widget's key and, for a text field, its text (typed but maybe not committed).
    struct Focus {
        std::string key;
        std::optional<juce::String> text;
    };
    [[nodiscard]] std::optional<Focus> focus() const {
        for (const auto& [key, c] : focusables_) {
            if (c->hasKeyboardFocus(true)) {
                const auto* e = dynamic_cast<const juce::TextEditor*>(c);
                return Focus{key, e != nullptr ? std::optional{e->getText()} : std::nullopt};
            }
        }
        return std::nullopt;
    }

    // Gives the widget of `f.key` the focus back after a rebuild, with the text it had.
    void restore(const Focus& f) {
        for (const auto& [key, c] : focusables_) {
            if (key == f.key) {
                if (auto* e = dynamic_cast<juce::TextEditor*>(c); e != nullptr && f.text) {
                    e->setText(*f.text, juce::dontSendNotification);
                }
                c->grabKeyboardFocus();
                return;
            }
        }
    }

private:
    void report(const foundation::Result<void>& r) {
        if (dead_) {
            return;
        }
        hooks_.error(r.ok() ? std::string{} : r.error().message);
        hooks_.changed();
    }

    juce::Label& label(const juce::String& text, juce::Rectangle<int> b, const char* token) {
        auto& l = *labels_.emplace_back(std::make_unique<juce::Label>());
        styleLabel(l, theme_, token);
        l.setText(text, juce::dontSendNotification);
        l.setBounds(b);
        addAndMakeVisible(l);
        return l;
    }

    void header(const juce::String& text, int& y) {
        label(text, {8, y, kPanelWidth - 36, 24}, "palette.amber.base");
        y += 28;
    }

    // Text editor committing on return and focus loss when the text changed.
    juce::TextEditor& textBox(std::string key, const juce::String& text, juce::Rectangle<int> b,
                              std::function<void(const juce::String&)> commit) {
        auto& e = *editors_.emplace_back(std::make_unique<juce::TextEditor>());
        focusables_.emplace_back(std::move(key), &e);
        styleEditor(e, theme_);
        e.setText(text, juce::dontSendNotification);
        e.setBounds(b);
        auto fire = [this, &e, original = text, commit = std::move(commit)] {
            if (!dead_ && e.getText() != original) {
                commit(e.getText());
            }
        };
        e.onReturnKey = fire;
        e.onFocusLost = fire;
        addAndMakeVisible(e);
        return e;
    }

    juce::ComboBox& combo(std::string key, const std::vector<std::string>& items,
                          const std::string& current, juce::Rectangle<int> b,
                          std::function<void(const juce::String&)> commit) {
        auto& c = *combos_.emplace_back(std::make_unique<juce::ComboBox>());
        focusables_.emplace_back(std::move(key), &c);
        styleCombo(c, theme_);
        int id = 1;
        for (const auto& it : items) {
            c.addItem(it, id);
            if (it == current) {
                c.setSelectedId(id, juce::dontSendNotification);
            }
            ++id;
        }
        c.setBounds(b);
        c.onChange = [this, &c, commit = std::move(commit)] {
            if (!dead_) {
                commit(c.getText());
            }
        };
        addAndMakeVisible(c);
        return c;
    }

    void addField(const Field& f, int& y) {
        label(f.label, {8, y, 100, kRowHeight - 4}, "color.text.secondary");
        const juce::Rectangle<int> b{112, y, kPanelWidth - 20 - 112 - 8, kRowHeight - 4};
        const auto commit = [this, key = f.key](const juce::String& v) {
            report(hooks_.setField(key, v.toStdString()));
        };
        switch (f.kind) {
        case Field::Kind::toggle: {
            auto& t = *toggles_.emplace_back(std::make_unique<juce::ToggleButton>());
            focusables_.emplace_back("field:" + f.key, &t);
            t.setToggleState(f.value == "true", juce::dontSendNotification);
            t.setColour(juce::ToggleButton::tickColourId, col(theme_, "palette.amber.base"));
            t.setColour(juce::ToggleButton::tickDisabledColourId,
                        col(theme_, "color.text.secondary"));
            t.setBounds(b);
            t.onClick = [this, &t, commit] {
                if (!dead_) {
                    commit(t.getToggleState() ? "true" : "false");
                }
            };
            addAndMakeVisible(t);
            break;
        }
        case Field::Kind::choice:
            combo("field:" + f.key, f.choices, f.value, b, commit);
            break;
        case Field::Kind::text:
        case Field::Kind::number:
        case Field::Kind::integer:
            textBox("field:" + f.key, f.value, b, commit);
            break;
        }
        y += kRowHeight;
    }

    void addBindingRow(std::size_t index, const pres::BindingEditorModel::Row& row, int& y) {
        auto w = std::make_shared<Widgets>();
        const auto apply = [this, index, w] {
            if (dead_) {
                return;
            }
            pres::BindingEditorModel::Row r;
            r.source = w->source->getText().toStdString();
            const auto d = w->direction->getText();
            r.direction = d == "in"      ? model::Direction::in
                          : d == "inout" ? model::Direction::inout
                                         : model::Direction::out;
            r.type = w->type->getText().toStdString();
            const auto number = [](const juce::TextEditor* e, const char* field,
                                   std::optional<int> empty = std::nullopt) {
                return pres::editor::parseRowInteger(e->getText().toStdString(), field, empty);
            };
            const auto channel = number(w->channel, "channel");
            const auto no = number(w->number, "number", -1);
            const auto min = number(w->min, "rangeMin");
            const auto max = number(w->max, "rangeMax");
            for (const auto* n : {&channel, &no, &min, &max}) {
                if (!n->ok()) {
                    report(n->error());
                    return;
                }
            }
            r.channel = channel.value();
            r.number = no.value();
            r.rangeMin = min.value();
            r.rangeMax = max.value();
            report(hooks_.updateRow(index, r));
        };
        const auto onText = [apply](const juce::String&) { apply(); };
        const char* dirName = row.direction == model::Direction::in      ? "in"
                              : row.direction == model::Direction::inout ? "inout"
                                                                         : "out";
        const auto key = [index](const char* part) {
            return "row:" + std::to_string(index) + ":" + part;
        };
        w->source = &combo(key("source"), sources_, row.source, {8, y, 100, 24}, onText);
        w->direction =
            &combo(key("direction"), {"out", "in", "inout"}, dirName, {112, y, 64, 24}, onText);
        w->type =
            &combo(key("type"), {"note", "cc", "programChange", "pitchBend", "channelPressure"},
                   row.type, {180, y, 132, 24}, onText);
        y += 28;
        label("ch", {8, y, 22, 24}, "color.text.secondary");
        w->channel = &textBox(key("channel"), juce::String(row.channel), {30, y, 34, 24}, onText);
        label("no", {68, y, 22, 24}, "color.text.secondary");
        w->number =
            &textBox(key("number"), row.number < 0 ? juce::String() : juce::String(row.number),
                     {90, y, 40, 24}, onText);
        label("min", {134, y, 28, 24}, "color.text.secondary");
        w->min = &textBox(key("min"), juce::String(row.rangeMin), {162, y, 50, 24}, onText);
        label("max", {216, y, 28, 24}, "color.text.secondary");
        w->max = &textBox(key("max"), juce::String(row.rangeMax), {244, y, 50, 24}, onText);
        auto& rm = *buttons_.emplace_back(std::make_unique<juce::TextButton>("x"));
        styleButton(rm, theme_);
        rm.setBounds(296, y, 20, 24);
        rm.onClick = [this, index] { report(hooks_.removeRow(index)); };
        addAndMakeVisible(rm);
        y += 34;
        widgets_.push_back(std::move(w));
    }

    struct Widgets {
        juce::ComboBox *source = nullptr, *direction = nullptr, *type = nullptr;
        juce::TextEditor *channel = nullptr, *number = nullptr, *min = nullptr, *max = nullptr;
    };

    const design::ResolvedTheme& theme_;
    Hooks hooks_;
    std::vector<std::string> sources_;
    bool dead_ = false;
    std::vector<std::unique_ptr<juce::Label>> labels_;
    std::vector<std::unique_ptr<juce::TextEditor>> editors_;
    std::vector<std::unique_ptr<juce::ComboBox>> combos_;
    std::vector<std::unique_ptr<juce::ToggleButton>> toggles_;
    std::vector<std::unique_ptr<juce::TextButton>> buttons_;
    std::vector<std::shared_ptr<Widgets>> widgets_;
    std::vector<std::pair<std::string, juce::Component*>> focusables_;
};

}  // namespace

struct EditorView::Impl final : juce::AsyncUpdater {
    Impl(EditorView& owner, UiDeps d)
        : view(owner), deps(d), mdeps{d.facade, d.types, d.theme, d.painters, d.clock},
          canvasModel(mdeps), inspector(d.facade, d.types, d.theme), bindings(d.facade, d.types),
          canvas(canvasModel, d.clock, d.theme) {
        for (auto* b : {&library, &undo, &redo, &grid, &connections, &play}) {
            styleButton(*b, d.theme);
            view.addAndMakeVisible(*b);
        }
        grid.setClickingTogglesState(true);
        grid.setToggleState(canvasModel.gridSnap(), juce::dontSendNotification);
        // Moving the focus first commits a field typed into but not yet committed.
        library.onClick = [this] {
            view.grabKeyboardFocus();
            static_cast<void>(deps.facade.closeProject());  // a failure stays open with a notice
        };
        undo.onClick = [this] { deps.facade.undo(); };
        redo.onClick = [this] { deps.facade.redo(); };
        grid.onClick = [this] { canvasModel.setGridSnap(grid.getToggleState()); };
        connections.onClick = [this] { showConnections(deps.facade, deps.theme, connections); };
        play.onClick = [this] {
            view.grabKeyboardFocus();
            deps.facade.enterPerformance();
        };

        for (const auto& item : pres::paletteItems(d.types)) {
            auto& b = *palette.emplace_back(std::make_unique<juce::TextButton>(item.title));
            styleButton(b, d.theme);
            b.onClick = [this, type = item.type] {
                canvasModel.addControl(type);
                view.grabKeyboardFocus();
            };
            view.addAndMakeVisible(b);
        }
        view.addAndMakeVisible(canvas);
        viewport.setViewedComponent(new juce::Component, true);
        viewport.setScrollBarsShown(true, false);
        view.addAndMakeVisible(viewport);

        selConn = canvasModel.selectionChanged.connect([this] { triggerAsyncUpdate(); });
        facadeConn = deps.facade.changed.connect([this] { triggerAsyncUpdate(); });
        handleAsyncUpdate();
    }

    ~Impl() override { cancelPendingUpdate(); }

    void handleAsyncUpdate() override {
        if (deps.facade.mode() != application::Mode::edit) {
            return;
        }
        undo.setEnabled(deps.facade.canUndo());
        redo.setEnabled(deps.facade.canRedo());
        const auto sel = canvasModel.selection();
        inspector.setSelection(sel);
        bindings.setSelection(sel);

        RightPanel::Hooks h;
        h.setField = [this](const std::string& k, const std::string& v) {
            return inspector.set(k, v);
        };
        h.updateRow = [this](std::size_t i, const pres::BindingEditorModel::Row& r) {
            return bindings.update(i, r);
        };
        h.addRow = [this] { return bindings.add(); };
        h.removeRow = [this](std::size_t i) { return bindings.remove(i); };
        h.error = [this](const std::string& e) { lastError = e; };
        h.changed = [this] { triggerAsyncUpdate(); };
        Shown now{sel, inspector.fields(), bindings.rows(), bindings.sources(), lastError};
        canvas.repaint();
        if (now == shown) {
            return;  // nothing the panel shows changed: keep its widgets, focus and typing
        }
        auto* old = dynamic_cast<RightPanel*>(viewport.getViewedComponent());
        const auto focus = old != nullptr ? old->focus() : std::nullopt;
        auto* panel = new RightPanel(deps.theme, std::move(h), now.fields, now.rows, now.sources,
                                     now.error, now.selection.has_value());
        shown = std::move(now);
        const auto scroll = viewport.getViewPositionY();
        viewport.setViewedComponent(panel, true);
        viewport.setViewPosition(0, scroll);
        if (focus) {
            panel->restore(*focus);  // the field clicked into, or typed into, keeps the focus
        }
        // The rebuild deletes a focused inspector field; keep ⌘Z and Delete reaching the view.
        if (juce::Component::getCurrentlyFocusedComponent() == nullptr) {
            view.grabKeyboardFocus();
        }
    }

    EditorView& view;
    UiDeps deps;
    pres::ModelDeps mdeps;
    pres::EditorCanvasModel canvasModel;
    pres::InspectorModel inspector;
    pres::BindingEditorModel bindings;
    Canvas canvas;
    juce::Viewport viewport;
    juce::TextButton library{"Library"}, undo{"Undo"}, redo{"Redo"}, grid{"Grid snap"},
        connections{"Connections"}, play{"Play"};
    std::vector<std::unique_ptr<juce::TextButton>> palette;
    std::string lastError;
    // What the right panel was last built from.
    struct Shown {
        std::optional<model::ControlId> selection;
        std::vector<Field> fields;
        std::vector<pres::BindingEditorModel::Row> rows;
        std::vector<std::string> sources;
        std::string error;
        friend bool operator==(const Shown&, const Shown&) = default;
    };
    std::optional<Shown> shown;
    foundation::Connection selConn, facadeConn;
};

EditorView::EditorView(UiDeps deps) : impl_(std::make_unique<Impl>(*this, deps)) {
    setWantsKeyboardFocus(true);
}

EditorView::~EditorView() = default;

void EditorView::paint(juce::Graphics& g) {
    g.fillAll(toColour(impl_->deps.theme.colour("color.surface.base")));
}

void EditorView::resized() {
    auto r = getLocalBounds();
    auto bar = r.removeFromTop(kToolbarHeight).reduced(6, 6);
    for (auto* b : {&impl_->library, &impl_->undo, &impl_->redo, &impl_->grid}) {
        b->setBounds(bar.removeFromLeft(92));
        bar.removeFromLeft(6);
    }
    impl_->play.setBounds(bar.removeFromRight(92));
    bar.removeFromRight(6);
    impl_->connections.setBounds(bar.removeFromRight(110));

    auto pal = r.removeFromLeft(kPaletteWidth).reduced(6);
    for (auto& b : impl_->palette) {
        b->setBounds(pal.removeFromTop(32));
        pal.removeFromTop(6);
    }
    impl_->viewport.setBounds(r.removeFromRight(kPanelWidth));
    impl_->canvas.setBounds(r);
}

bool EditorView::keyPressed(const juce::KeyPress& key) {
    auto& f = impl_->deps.facade;
    const auto m = key.getModifiers();
    if (m.isCommandDown() && key.getKeyCode() == 'Z') {
        if (m.isShiftDown()) {
            f.redo();
        } else {
            f.undo();
        }
        return true;
    }
    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) {
        impl_->canvasModel.deleteSelection();
        return true;
    }
    return false;
}

}  // namespace ms::ui_juce
