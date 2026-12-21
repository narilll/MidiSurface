#include "ms/ui_juce/editor/EditorView.h"

#include "EditorStyle.h"
#include "PageTabs.h"

#include "ms/presentation/editor/BindingEditorModel.h"
#include "ms/presentation/editor/EditorCanvasModel.h"
#include "ms/presentation/editor/EditorRules.h"
#include "ms/presentation/editor/InspectorModel.h"
#include "ms/ui_juce/connections/Connections.h"
#include "ms/ui_juce/monitor/Monitor.h"
#include "ms/ui_juce/render/Render.h"
#include "ms/ui_juce/settings/Settings.h"

#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ms::ui_juce {
namespace {

namespace pres = presentation;
using Field = pres::InspectorModel::Field;
using estyle::col;
using estyle::px;

constexpr int kTouchSlop = 10;    // UI_UX_SPEC kTouchSlop, pt
constexpr int kTileDragSlop = 4;  // pointer slop, pt

// Canvas: the scene painted by renderScene plus grid dots and the editor overlay.
class Canvas final : public juce::Component, private juce::Timer {
public:
    Canvas(pres::EditorCanvasModel& model, const foundation::Clock& clock,
           const design::ResolvedTheme& theme, std::function<void()> frame,
           std::function<void(juce::Point<int>)> contextMenu)
        : model_(model), clock_(clock), theme_(theme), frame_(std::move(frame)),
          contextMenu_(std::move(contextMenu)), vblank_(this, [this] {
              if (model_.onFrame()) {
                  repaint();
              }
              frame_();
          }) {}

    void resized() override {
        model_.setViewport({static_cast<float>(getWidth()), static_cast<float>(getHeight())});
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(col(theme_, "color.surface.chrome"));
        renderScene(g, model_.scene());
        const auto& o = model_.overlay();
        const auto accent = col(theme_, "palette.amber.base");
        const auto selected = col(theme_, "color.state.selected");
        if (o.gridStep >= 4.F) {
            g.setColour(col(theme_, "color.text.secondary")
                            .withAlpha(estyle::num(theme_, "component.editor.gridDotAlpha")));
            const auto columns = static_cast<int>((o.canvasRect.width) / o.gridStep);
            const auto rows = static_cast<int>((o.canvasRect.height) / o.gridStep);
            for (int row = 0; row <= rows; ++row) {
                const float y = o.canvasRect.y + (static_cast<float>(row) * o.gridStep);
                for (int column = 0; column <= columns; ++column) {
                    const float x = o.canvasRect.x + (static_cast<float>(column) * o.gridStep);
                    g.fillRect(x - 0.5F, y - 0.5F, 1.F, 1.F);
                }
            }
        }
        for (const auto& r : o.selected) {
            g.setColour(selected);
            g.drawRect(toRect(r), estyle::num(theme_, "stroke.regular"));
        }
        if (o.handlesVisible) {
            for (const auto& h : o.handles) {
                g.setColour(col(theme_, "color.surface.base"));
                g.fillRect(toRect(h));
                g.setColour(selected);
                g.drawRect(toRect(h), estyle::num(theme_, "stroke.hairline"));
            }
        }
        if (o.marquee) {
            g.setColour(col(theme_, "component.chrome.marqueeFill"));
            g.fillRect(toRect(*o.marquee));
            g.setColour(selected);
            g.drawRect(toRect(*o.marquee), estyle::num(theme_, "stroke.hairline"));
        }
        if (o.learnArmed) {
            juce::Path p;
            p.addRectangle(toRect(*o.learnArmed));
            juce::Path dashed;
            const float dash = estyle::num(theme_, "space.1");
            const std::array<float, 2> dashes{dash, dash};
            juce::PathStrokeType(estyle::num(theme_, "stroke.emphasis"))
                .createDashedStroke(dashed, p, dashes.data(), 2);
            g.setColour(accent);
            g.fillPath(dashed);
        }
    }

    void mouseDown(const juce::MouseEvent& e) override {
        if (auto* p = findParentComponentOfClass<EditorView>()) {
            p->grabKeyboardFocus();
        }
        stopTimer();
        suppressUp_ = false;
        if (e.mods.isPopupMenu()) {
            // Right-click or ⌃-click: the menu acts on the selection; a click outside it selects
            // the control under the pointer first.
            if (!insideSelection(e.position)) {
                send(e, control_engine::PointerPhase::down);
                send(e, control_engine::PointerPhase::up);
            }
            suppressUp_ = true;
            contextMenu_(e.getScreenPosition());
            return;
        }
        send(e, control_engine::PointerPhase::down);
        if (e.source.isTouch()) {
            pressed_.emplace(e);
            startTimer(px(theme_, "motion.duration.longPress"));
        }
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (suppressUp_) {
            return;
        }
        if (isTimerRunning() && e.getDistanceFromDragStart() > kTouchSlop) {
            stopTimer();
        }
        send(e, control_engine::PointerPhase::move);
    }
    void mouseUp(const juce::MouseEvent& e) override {
        stopTimer();
        pressed_.reset();
        if (!suppressUp_) {
            send(e, control_engine::PointerPhase::up);
        }
        suppressUp_ = false;
    }

private:
    static juce::Rectangle<float> toRect(const foundation::Rect& r) {
        return {r.x, r.y, r.width, r.height};
    }

    bool insideSelection(juce::Point<float> p) const {
        for (const auto& r : model_.overlay().selected) {
            if (toRect(r).contains(p)) {
                return true;
            }
        }
        return false;
    }

    // Touch long press without slop: the gesture ends and the context menu opens (UX-GEST-03).
    void timerCallback() override {
        stopTimer();
        if (pressed_) {
            const auto position = pressed_->getScreenPosition();
            send(*pressed_, control_engine::PointerPhase::cancel);
            suppressUp_ = true;
            contextMenu_(position);
        }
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
    std::function<void()> frame_;
    std::function<void(juce::Point<int>)> contextMenu_;
    std::optional<juce::MouseEvent> pressed_;
    bool suppressUp_ = false;
    juce::VBlankAttachment vblank_;
};

// One palette tile: tap adds; a drag past the slop previews and drops through the owner.
class PaletteTile final : public juce::Component {
public:
    struct Hooks {
        std::function<void(const juce::MouseEvent&)> drag;  // once past the slop, every move
        std::function<void(const juce::MouseEvent&)> drop;
        std::function<void()> tap;
    };
    PaletteTile(const design::ResolvedTheme& theme, std::string title, Hooks hooks)
        : theme_(theme), title_(std::move(title)), hooks_(std::move(hooks)) {}

    void paint(juce::Graphics& g) override {
        g.setColour(col(theme_, "color.surface.raised"));
        g.fillRoundedRectangle(getLocalBounds().toFloat(), estyle::num(theme_, "radius.md"));
        g.setColour(col(theme_, "color.text.primary"));
        g.setFont(estyle::font(theme_, "type.size.xs"));
        g.drawFittedText(title_, getLocalBounds().reduced(px(theme_, "space.1")),
                         juce::Justification::centred, 2);
    }
    void mouseDown(const juce::MouseEvent& /*event*/) override { dragging_ = false; }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (dragging_ || e.getDistanceFromDragStart() > kTileDragSlop) {
            dragging_ = true;
            hooks_.drag(e);
        }
    }
    void mouseUp(const juce::MouseEvent& e) override {
        if (dragging_) {
            hooks_.drop(e);
        } else {
            hooks_.tap();
        }
        dragging_ = false;
    }

private:
    const design::ResolvedTheme& theme_;
    std::string title_;
    Hooks hooks_;
    bool dragging_ = false;
};

// Floating tile that follows the pointer during a palette drag.
class DragPreview final : public juce::Component {
public:
    DragPreview(const design::ResolvedTheme& theme, juce::String title)
        : theme_(theme), title_(std::move(title)) {
        setInterceptsMouseClicks(false, false);
    }
    void paint(juce::Graphics& g) override {
        g.setColour(col(theme_, "color.surface.raised")
                        .withAlpha(estyle::num(theme_, "component.chrome.dragPreviewAlpha")));
        g.fillRoundedRectangle(getLocalBounds().toFloat(), estyle::num(theme_, "radius.md"));
        g.setColour(col(theme_, "color.state.selected"));
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5F),
                               estyle::num(theme_, "radius.md"),
                               estyle::num(theme_, "stroke.hairline"));
        g.setColour(col(theme_, "color.text.primary"));
        g.setFont(estyle::font(theme_, "type.size.xs"));
        g.drawFittedText(title_, getLocalBounds().reduced(px(theme_, "space.1")),
                         juce::Justification::centred, 2);
    }

private:
    const design::ResolvedTheme& theme_;
    juce::String title_;
};

// A button that does not click when its touch scrolled the panel's viewport. JUCE's drag-to-scroll
// keeps the press and the button moves with the finger, so a scroll that started on a toggle
// flipped it (an iPad knob found with `invert` on).
template <typename B>
class ScrollSafe final : public B {
public:
    using B::B;
    void mouseUp(const juce::MouseEvent& e) override {
        const auto* v = this->template findParentComponentOfClass<juce::Viewport>();
        if (v != nullptr && v->isCurrentlyScrollingOnDrag()) {
            this->setState(juce::Button::buttonNormal);
            return;
        }
        B::mouseUp(e);
    }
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
        std::function<foundation::Result<void>(std::optional<std::size_t>)> learn;
        std::function<void()> cancelLearn;
        std::function<void(juce::Component&)> connections;
        std::function<void(const std::string&)> error;  // "" clears
        std::function<void()> changed;                  // request a rebuild
    };
    struct Content {
        std::string title;
        std::vector<Field> fields;
        std::vector<pres::BindingEditorModel::Row> rows;
        std::vector<std::string> sources;
        std::string error;
        bool hasControl = false;  // exactly one control: binding section
        pres::BindingEditorModel::LearnView learn;
    };

    RightPanel(const design::ResolvedTheme& theme, Hooks hooks, Content c, int width)
        : theme_(theme), hooks_(std::move(hooks)), sources_(std::move(c.sources)), width_(width) {
        const int m = px(theme_, "space.2");
        const int sh = px(theme_, "component.chrome.sectionHeaderHeight");
        int y = m;
        header(c.title, y);
        for (const auto& f : c.fields) {
            addField(f, y);
        }
        if (c.hasControl) {
            y += m;
            header("Bindings", y, true, c.learn);
            for (std::size_t i = 0; i < c.rows.size(); ++i) {
                addBindingRow(i, c.rows[i], c.learn, y);
            }
            auto& add = *buttons_.emplace_back(
                std::make_unique<ScrollSafe<juce::TextButton>>("Add binding"));
            estyle::styleButton(add, theme_);
            add.setBounds(m, y, px(theme_, "component.chrome.addButtonWidth"),
                          px(theme_, "component.chrome.inputHeight"));
            add.onClick = [this] { report(hooks_.addRow()); };
            addAndMakeVisible(add);
            y += px(theme_, "component.chrome.rowHeight");
        }
        if (!c.error.empty()) {
            auto& l = label(c.error, {m, y, width_ - (2 * m), sh + px(theme_, "space.2")},
                            "palette.amber.base");
            l.setMinimumHorizontalScale(1.F);
            y += sh + (2 * m);
        }
        setSize(width_, y + m);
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
                    e->setText(*f.text, juce::dontSendNotification != 0U);
                }
                c->grabKeyboardFocus();
                return;
            }
        }
    }

private:
    void report(const foundation::Result<void>& r) const {
        if (dead_) {
            return;
        }
        hooks_.error(r.ok() ? std::string{} : r.error().message);
        hooks_.changed();
    }

    juce::Label& label(const juce::String& text, juce::Rectangle<int> b, const char* token,
                       const char* size = "type.size.sm") {
        auto& l = *labels_.emplace_back(std::make_unique<juce::Label>());
        estyle::styleLabel(l, theme_, token, size);
        l.setText(text, juce::dontSendNotification);
        l.setBounds(b);
        addAndMakeVisible(l);
        return l;
    }

    juce::TextButton& button(const juce::String& text, juce::Rectangle<int> b,
                             std::function<void()> onClick) {
        auto& t = *buttons_.emplace_back(std::make_unique<ScrollSafe<juce::TextButton>>(text));
        estyle::styleButton(t, theme_);
        t.setBounds(b);
        t.onClick = [this, f = std::move(onClick)] {
            if (!dead_) {
                f();
            }
        };
        addAndMakeVisible(t);
        return t;
    }

    // Learn status of one target: Learn button, or the waiting text with Cancel (UX-LEARN-02).
    void learnControls(bool armedHere, const pres::BindingEditorModel::LearnView& lv,
                       std::optional<std::size_t> row, juce::Rectangle<int> b) {
        const auto bw = px(theme_, "component.chrome.tabMinWidth");
        if (!armedHere) {
            button("Learn", b.withWidth(bw), [this, row] { report(hooks_.learn(row)); });
            return;
        }
        auto r = b;
        button("Cancel", r.removeFromRight(bw), [this] {
            hooks_.cancelLearn();
            hooks_.changed();
        });
        const bool noInput = lv.text == "No MIDI input connected";
        if (noInput) {
            button(juce::String::fromUTF8("Connections…"),
                   r.removeFromRight(bw + px(theme_, "space.4")),
                   [this] { hooks_.connections(*this); });
        }
        label(lv.text, r, "palette.amber.base", "type.size.xs");
    }

    void header(const juce::String& text, int& y, bool withLearn = false,
                const pres::BindingEditorModel::LearnView& lv = {}) {
        const int m = px(theme_, "space.2");
        const int sh = px(theme_, "component.chrome.sectionHeaderHeight");
        const bool armedHere = lv.armed && !lv.row;
        if (withLearn && !armedHere) {
            label(text, {m, y, width_ / 2, sh}, "palette.amber.base");
            learnControls(false, lv, std::nullopt,
                          {width_ - m - px(theme_, "component.chrome.tabMinWidth"), y,
                           px(theme_, "component.chrome.tabMinWidth"), sh});
            y += sh + px(theme_, "space.1");
            return;
        }
        label(text, {m, y, width_ - (2 * m), sh}, "palette.amber.base");
        y += sh + px(theme_, "space.1");
        if (armedHere) {
            learnControls(true, lv, std::nullopt,
                          {m, y, width_ - (2 * m), px(theme_, "component.chrome.inputHeight")});
            y += px(theme_, "component.chrome.rowHeight");
        }
    }

    // Text editor committing on return and focus loss when the text changed.
    juce::TextEditor& textBox(std::string key, const juce::String& text, juce::Rectangle<int> b,
                              std::function<void(const juce::String&)> commit) {
        auto& e = *editors_.emplace_back(std::make_unique<juce::TextEditor>());
        focusables_.emplace_back(std::move(key), &e);
        estyle::styleEditor(e, theme_);
        e.setText(text, juce::dontSendNotification != 0U);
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
        estyle::styleCombo(c, theme_);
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
        const int m = px(theme_, "space.2");
        const int ih = px(theme_, "component.chrome.inputHeight");
        const int labelW = width_ / 3;
        label(f.label, {m, y, labelW, ih}, "color.text.secondary");
        const juce::Rectangle<int> b{m + labelW, y, width_ - (2 * m) - labelW, ih};
        const auto commit = [this, key = f.key](const juce::String& v) {
            report(hooks_.setField(key, v.toStdString()));
        };
        switch (f.kind) {
        case Field::Kind::toggle: {
            auto& t = *toggles_.emplace_back(std::make_unique<ScrollSafe<juce::ToggleButton>>());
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
        y += px(theme_, "component.chrome.rowHeight");
    }

    void addBindingRow(std::size_t index, const pres::BindingEditorModel::Row& row,
                       const pres::BindingEditorModel::LearnView& lv, int& y) {
        const int m = px(theme_, "space.2");
        const int g = px(theme_, "space.half");
        const int ih = px(theme_, "component.chrome.inputHeight");
        const int lineH = ih + px(theme_, "space.1");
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
        // Line 1: source, direction, type, remove.
        const int srcW = width_ * 3 / 10;
        const int dirW = width_ / 5;
        const int rmW = ih;
        const int typeW = width_ - (2 * m) - srcW - dirW - rmW - (3 * g);
        int x = m;
        w->source = &combo(key("source"), sources_, row.source, {x, y, srcW, ih}, onText);
        x += srcW + g;
        w->direction =
            &combo(key("direction"), {"out", "in", "inout"}, dirName, {x, y, dirW, ih}, onText);
        x += dirW + g;
        w->type =
            &combo(key("type"), {"note", "cc", "programChange", "pitchBend", "channelPressure"},
                   row.type, {x, y, typeW, ih}, onText);
        x += typeW + g;
        button("x", {x, y, rmW, ih}, [this, index] { report(hooks_.removeRow(index)); });
        y += lineH;
        // Line 2: channel, number, range.
        const int lw = width_ / 12;
        const int bw = (width_ - (2 * m) - (4 * lw) - (7 * g)) / 4;
        x = m;
        const auto pair = [&](const char* text, const char* part, const juce::String& value,
                              juce::TextEditor*& out) {
            label(text, {x, y, lw, ih}, "color.text.secondary", "type.size.xs");
            x += lw + g;
            out = &textBox(key(part), value, {x, y, bw, ih}, onText);
            x += bw + g;
        };
        pair("ch", "channel", juce::String(row.channel), w->channel);
        pair("no", "number", row.number < 0 ? juce::String() : juce::String(row.number), w->number);
        pair("min", "min", juce::String(row.rangeMin), w->min);
        pair("max", "max", juce::String(row.rangeMax), w->max);
        y += lineH;
        // Line 3: learn.
        learnControls(lv.armed && lv.row && *lv.row == index, lv, index,
                      {m, y, width_ - (2 * m), ih});
        y += lineH;
        widgets_.push_back(std::move(w));
    }

    struct Widgets {
        juce::ComboBox *source = nullptr, *direction = nullptr, *type = nullptr;
        juce::TextEditor *channel = nullptr, *number = nullptr, *min = nullptr, *max = nullptr;
    };

    const design::ResolvedTheme& theme_;
    Hooks hooks_;
    std::vector<std::string> sources_;
    int width_;
    bool dead_ = false;
    std::vector<std::unique_ptr<juce::Label>> labels_;
    std::vector<std::unique_ptr<juce::TextEditor>> editors_;
    std::vector<std::unique_ptr<juce::ComboBox>> combos_;
    std::vector<std::unique_ptr<juce::ToggleButton>> toggles_;
    std::vector<std::unique_ptr<juce::TextButton>> buttons_;
    std::vector<std::shared_ptr<Widgets>> widgets_;
    std::vector<std::pair<std::string, juce::Component*>> focusables_;
};

// Palette tiles on a grid inside a viewport content component.
class PaletteList final : public juce::Component {
public:
    explicit PaletteList(const design::ResolvedTheme& theme) : theme_(theme) {}
    // Impl fills and reads the tile list.
    // NOLINTNEXTLINE(cppcoreguidelines-non-private-member-variables-in-classes,misc-non-private-member-variables-in-classes)
    std::vector<std::unique_ptr<PaletteTile>> tiles;

    // Lays the tiles out for `width`; returns the height used.
    int layoutFor(int width) {
        const int tile = px(theme_, "component.chrome.paletteTile");
        const int gap = px(theme_, "space.2");
        const int cols = std::max(1, (width - gap) / (tile + gap));
        int i = 0;
        for (auto& t : tiles) {
            t->setBounds(gap + ((i % cols) * (tile + gap)), gap + ((i / cols) * (tile + gap)), tile,
                         tile);
            ++i;
        }
        const int rows = (i + cols - 1) / cols;
        const int h = gap + (rows * (tile + gap));
        setSize(width, h);
        return h;
    }

private:
    const design::ResolvedTheme& theme_;
};

}  // namespace

struct EditorView::Impl final : juce::AsyncUpdater {
    Impl(EditorView& owner, UiDeps d)
        : view(owner), deps(d), mdeps{d.facade, d.types, d.theme, d.painters, d.clock},
          canvasModel(mdeps), inspector(d.facade, d.types, d.theme), bindings(d.facade, d.types),
          canvas(
              canvasModel, d.clock, d.theme,
              [this] {
                  if (bindings.learnView() != shownLearn) {
                      triggerAsyncUpdate();
                  }
              },
              [this](juce::Point<int> p) { openContextMenu(p); }),
          tabs(d.theme,
               PageTabs::Hooks{
                   [this] { return canvasModel.pages(); },
                   [this](std::size_t i) { canvasModel.selectPage(i); },
                   [this] { static_cast<void>(canvasModel.addPage()); },
                   [this](std::size_t i, const std::string& n) {
                       return canvasModel.renamePage(i, n);
                   },
                   [this](std::size_t a, std::size_t b) { return canvasModel.movePage(a, b); },
                   [this](std::size_t i) { return canvasModel.deletePage(i); }}),
          palette(d.theme) {
        for (auto* b : toolbar()) {
            estyle::styleButton(*b, d.theme);
            view.addAndMakeVisible(*b);
        }
        for (auto* b : {&select, &grid, &paletteToggle, &inspectorToggle}) {
            b->setClickingTogglesState(true);
        }
        paletteToggle.setToggleState(true, juce::dontSendNotification);
        inspectorToggle.setToggleState(true, juce::dontSendNotification);
        // Moving the focus first commits a field typed into but not yet committed.
        library.onClick = [this] { closeProject(); };
        undo.onClick = [this] { deps.facade.undo(); };
        redo.onClick = [this] { deps.facade.redo(); };
        select.onClick = [this] { canvasModel.setSelectMode(select.getToggleState()); };
        duplicate.onClick = [this] { canvasModel.duplicate(); };
        remove.onClick = [this] { canvasModel.deleteSelection(); };
        grid.onClick = [this] { canvasModel.setGridSnap(grid.getToggleState()); };
        paletteToggle.onClick = [this] {
            setPanels(paletteToggle.getToggleState(), showInspector);
        };
        inspectorToggle.onClick = [this] {
            setPanels(showPalette, inspectorToggle.getToggleState());
        };
        monitor.onClick = [this] { showMonitor(deps, monitor); };
        settings.onClick = [this] { showSettings(deps, settings); };
        connections.onClick = [this] { showConnections(deps.facade, deps.theme, connections); };
        play.onClick = [this] {
            view.grabKeyboardFocus();
            deps.facade.enterPerformance();
        };

        for (const auto& item : pres::paletteItems(d.types)) {
            PaletteTile::Hooks h;
            h.tap = [this, type = item.type] {
                canvasModel.addControl(type);
                view.grabKeyboardFocus();
            };
            h.drag = [this, title = item.title](const juce::MouseEvent& e) {
                dragPreview(title, e);
            };
            h.drop = [this, type = item.type](const juce::MouseEvent& e) { drop(type, e); };
            auto& t = *palette.tiles.emplace_back(
                std::make_unique<PaletteTile>(d.theme, item.title, std::move(h)));
            palette.addAndMakeVisible(t);
        }
        paletteViewport.setViewedComponent(&palette, false);
        paletteViewport.setScrollBarsShown(true, false);
        view.addAndMakeVisible(paletteViewport);
        view.addAndMakeVisible(tabs);
        view.addAndMakeVisible(canvas);
        viewport.setViewedComponent(new juce::Component, true);
        viewport.setScrollBarsShown(true, false);
        view.addAndMakeVisible(viewport);

        selConn = canvasModel.selectionChanged.connect([this] { triggerAsyncUpdate(); });
        facadeConn = deps.facade.changed.connect([this] { triggerAsyncUpdate(); });
        handleAsyncUpdate();
    }

    ~Impl() override { cancelPendingUpdate(); }

    std::vector<juce::TextButton*> toolbar() {
        return {&library,  &undo,        &redo,          &select,          &duplicate,
                &remove,   &grid,        &paletteToggle, &inspectorToggle, &monitor,
                &settings, &connections, &play};
    }

    void closeProject() {
        view.grabKeyboardFocus();
        static_cast<void>(deps.facade.closeProject());  // a failure stays open with a notice
    }

    void setPanels(bool palettePanel, bool inspectorPanel) {
        showPalette = palettePanel;
        showInspector = inspectorPanel;
        userToggled = true;
        paletteToggle.setToggleState(showPalette, juce::dontSendNotification);
        inspectorToggle.setToggleState(showInspector, juce::dontSendNotification);
        view.resized();
    }

    void syncSelection() {
        inspector.setSelection(canvasModel.selectedControls());
        bindings.setSelection(canvasModel.selection());
    }

    void startLearn() {
        syncSelection();
        if (canvasModel.selection()) {
            const auto r = bindings.learn(std::nullopt);
            lastError = r.ok() ? std::string{} : r.error().message;
            triggerAsyncUpdate();
        }
    }

    void dragPreview(const juce::String& title, const juce::MouseEvent& e) {
        if (!preview) {
            preview = std::make_unique<DragPreview>(deps.theme, title);
            const auto s = px(deps.theme, "component.chrome.paletteTile");
            preview->setSize(s, s);
            view.addAndMakeVisible(*preview);
        }
        preview->setCentrePosition(e.getEventRelativeTo(&view).getPosition());
    }

    void drop(const std::string& type, const juce::MouseEvent& e) {
        preview.reset();
        const auto p = e.getEventRelativeTo(&view).getPosition();
        if (canvas.getBounds().contains(p)) {
            const auto c = p - canvas.getPosition();
            canvasModel.addControlAt(type, {static_cast<float>(c.x), static_cast<float>(c.y)});
            view.grabKeyboardFocus();
        }
    }

    void openContextMenu(juce::Point<int> screen) {
        view.grabKeyboardFocus();
        syncSelection();
        const bool has = !canvasModel.selectedControls().empty();
        juce::PopupMenu m;
        if (has) {
            m.addItem(1, "Cut");
            m.addItem(2, "Copy");
        }
        m.addItem(3, "Paste", canvasModel.canPaste());
        if (has) {
            m.addItem(4, "Duplicate");
            m.addItem(5, "Delete");
            m.addItem(6, "MIDI Learn", canvasModel.selection().has_value());
        } else {
            m.addItem(7, "Select all");
        }
        m.showMenuAsync(juce::PopupMenu::Options{}.withTargetScreenArea({screen.x, screen.y, 1, 1}),
                        [sp = juce::Component::SafePointer<EditorView>(&view)](int r) {
                            if (sp == nullptr) {
                                return;
                            }
                            auto& i = *sp->impl_;
                            switch (r) {
                            case 1:
                                i.canvasModel.cut();
                                break;
                            case 2:
                                i.canvasModel.copy();
                                break;
                            case 3:
                                i.canvasModel.paste();
                                break;
                            case 4:
                                i.canvasModel.duplicate();
                                break;
                            case 5:
                                i.canvasModel.deleteSelection();
                                break;
                            case 6:
                                i.startLearn();
                                break;
                            case 7:
                                i.canvasModel.selectAll();
                                break;
                            default:
                                break;
                            }
                        });
    }

    void handleAsyncUpdate() override {
        if (deps.facade.mode() != application::Mode::edit) {
            return;
        }
        undo.setEnabled(deps.facade.canUndo());
        redo.setEnabled(deps.facade.canRedo());
        grid.setToggleState(canvasModel.gridSnap(), juce::dontSendNotification);
        select.setToggleState(canvasModel.selectMode(), juce::dontSendNotification);
        tabs.refresh();
        syncSelection();

        RightPanel::Hooks h;
        h.setField = [this](const std::string& k, const std::string& v) {
            return inspector.set(k, v);
        };
        h.updateRow = [this](std::size_t i, const pres::BindingEditorModel::Row& r) {
            return bindings.update(i, r);
        };
        h.addRow = [this] { return bindings.add(); };
        h.removeRow = [this](std::size_t i) { return bindings.remove(i); };
        h.learn = [this](std::optional<std::size_t> row) { return bindings.learn(row); };
        h.cancelLearn = [this] { bindings.cancelLearn(); };
        h.connections = [this](juce::Component& anchor) {
            showConnections(deps.facade, deps.theme, anchor);
        };
        h.error = [this](const std::string& e) { lastError = e; };
        h.changed = [this] { triggerAsyncUpdate(); };
        shownLearn = bindings.learnView();
        const auto sel = canvasModel.selection();
        Shown now{canvasModel.selectedControls(),
                  inspector.title(),
                  inspector.fields(),
                  sel ? bindings.rows() : std::vector<pres::BindingEditorModel::Row>{},
                  bindings.sources(),
                  lastError,
                  shownLearn};
        canvas.repaint();
        if (shown && now == *shown) {
            return;  // nothing the panel shows changed: keep its widgets, focus and typing
        }
        auto* old = dynamic_cast<RightPanel*>(viewport.getViewedComponent());
        const auto focus = old != nullptr ? old->focus() : std::nullopt;
        auto* panel = new RightPanel(
            deps.theme, std::move(h),
            {now.title, now.fields, now.rows, now.sources, now.error, sel.has_value(), now.learn},
            px(deps.theme, "component.chrome.inspectorWidth") - viewport.getScrollBarThickness());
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

    [[nodiscard]] int gridStep() const {
        const auto& p = deps.facade.project();
        return p.layoutVariants.empty() ? 8 : std::max(1, p.layoutVariants.front().grid.size);
    }

    // Silenced: one switch over the shortcut table (UI_UX_SPEC §12)
    // NOLINTNEXTLINE(readability-function-cognitive-complexity)
    bool keyPressed(const juce::KeyPress& key) {
        // Canvas shortcuts are inactive while a text field has focus.
        if (dynamic_cast<juce::TextEditor*>(juce::Component::getCurrentlyFocusedComponent()) !=
            nullptr) {
            return false;
        }
        const auto m = key.getModifiers();
        const bool cmd = m.isCommandDown();
        const bool shift = m.isShiftDown();
        const bool alt = m.isAltDown();
        const bool ctrl = m.isCtrlDown();
        const int k = key.getKeyCode();
        auto& f = deps.facade;
        if (cmd && alt) {
            if (k == 'I') {
                setPanels(showPalette, !showInspector);
                return true;
            }
            if (k == 'P') {
                setPanels(!showPalette, showInspector);
                return true;
            }
            if (k == 'M') {
                showMonitor(deps, monitor);
                return true;
            }
            return false;
        }
        if (cmd) {
            switch (k) {
            case 'Z':
                if (shift) {
                    f.redo();
                } else {
                    f.undo();
                }
                return true;
            case 'C':
                canvasModel.copy();
                return true;
            case 'X':
                canvasModel.cut();
                return true;
            case 'V':
                canvasModel.paste();
                return true;
            case 'D':
                canvasModel.duplicate();
                return true;
            case 'A':
                canvasModel.selectAll();
                return true;
            case '\'':
                canvasModel.setGridSnap(!canvasModel.gridSnap());
                triggerAsyncUpdate();
                return true;
            case 'L':
                startLearn();
                return true;
            case 'N':
                if (shift) {
                    static_cast<void>(canvasModel.addPage());
                    return true;
                }
                return false;
            case 'E':
                view.grabKeyboardFocus();
                f.enterPerformance();
                return true;
            case 'W':
                closeProject();
                return true;
            case 'K':
                if (shift) {
                    showConnections(f, deps.theme, connections);
                    return true;
                }
                return false;
            case ',':
                showSettings(deps, settings);
                return true;
            default:
                return false;
            }
        }
        if (ctrl && key.isKeyCode(juce::KeyPress::tabKey)) {
            const auto pages = canvasModel.pages();
            if (pages.size() > 1) {
                std::size_t cur = 0;
                for (std::size_t i = 0; i < pages.size(); ++i) {
                    cur = pages[i].active ? i : cur;
                }
                canvasModel.selectPage(shift ? (cur + pages.size() - 1) % pages.size()
                                             : (cur + 1) % pages.size());
            }
            return true;
        }
        if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) {
            canvasModel.deleteSelection();
            return true;
        }
        if (key == juce::KeyPress::escapeKey || (key.isKeyCode(juce::KeyPress::escapeKey))) {
            if (bindings.learnView().armed) {
                bindings.cancelLearn();
                triggerAsyncUpdate();
            } else {
                canvasModel.clearSelection();
            }
            return true;
        }
        const int step = shift ? gridStep() : 1;
        if (key.isKeyCode(juce::KeyPress::leftKey)) {
            canvasModel.nudge(-step, 0);
            return true;
        }
        if (key.isKeyCode(juce::KeyPress::rightKey)) {
            canvasModel.nudge(step, 0);
            return true;
        }
        if (key.isKeyCode(juce::KeyPress::upKey)) {
            canvasModel.nudge(0, -step);
            return true;
        }
        if (key.isKeyCode(juce::KeyPress::downKey)) {
            canvasModel.nudge(0, step);
            return true;
        }
        return false;
    }

    EditorView& view;
    UiDeps deps;
    pres::ModelDeps mdeps;
    pres::EditorCanvasModel canvasModel;
    pres::InspectorModel inspector;
    pres::BindingEditorModel bindings;
    Canvas canvas;
    PageTabs tabs;
    PaletteList palette;
    juce::Viewport paletteViewport;
    juce::Viewport viewport;
    juce::TextButton library{"Library"}, undo{"Undo"}, redo{"Redo"}, select{"Select"},
        duplicate{"Duplicate"}, remove{"Delete"}, grid{"Snap"}, paletteToggle{"Palette"},
        inspectorToggle{"Inspector"}, monitor{"Monitor"}, settings{"Settings"},
        connections{"Connections"}, play{"Play"};
    std::unique_ptr<DragPreview> preview;
    std::string lastError;
    bool showPalette = true, showInspector = true, userToggled = false;
    pres::BindingEditorModel::LearnView shownLearn;
    // What the right panel was last built from.
    struct Shown {
        std::vector<model::ControlId> selection;
        std::string title;
        std::vector<Field> fields;
        std::vector<pres::BindingEditorModel::Row> rows;
        std::vector<std::string> sources;
        std::string error;
        pres::BindingEditorModel::LearnView learn;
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
    const auto& t = impl_->deps.theme;
    // Narrow windows (iPad portrait) start with the side panels hidden until toggled.
    if (!impl_->userToggled && getWidth() > 0) {
        const bool wide = getWidth() >= (2 * (px(t, "component.chrome.paletteWidth") +
                                              px(t, "component.chrome.inspectorWidth"))) -
                                            px(t, "component.chrome.paletteWidth");
        impl_->showPalette = impl_->showInspector = wide;
        impl_->paletteToggle.setToggleState(wide, juce::dontSendNotification);
        impl_->inspectorToggle.setToggleState(wide, juce::dontSendNotification);
    }
    auto r = getLocalBounds();
    const int gap = px(t, "space.1");
    auto bar = r.removeFromTop(px(t, "component.chrome.toolbarHeight")).reduced(gap, gap);
    const auto buttons = impl_->toolbar();
    const int n = static_cast<int>(buttons.size());
    const int bw = std::clamp((bar.getWidth() - ((n - 1) * gap)) / n,
                              px(t, "component.chrome.toolbarButtonMinWidth"),
                              px(t, "component.chrome.toolbarButtonMaxWidth"));
    // Left group up to the toggles; the Monitor, Settings, Connect and Play group at the right.
    for (auto* b : buttons) {
        const bool right = b == &impl_->monitor || b == &impl_->settings ||
                           b == &impl_->connections || b == &impl_->play;
        if (!right) {
            b->setBounds(bar.removeFromLeft(bw));
            bar.removeFromLeft(gap);
        }
    }
    for (auto* b : {&impl_->play, &impl_->connections, &impl_->settings, &impl_->monitor}) {
        b->setBounds(bar.removeFromRight(bw));
        bar.removeFromRight(gap);
    }

    impl_->paletteViewport.setVisible(impl_->showPalette);
    if (impl_->showPalette) {
        auto pal = r.removeFromLeft(px(t, "component.chrome.paletteWidth"));
        impl_->paletteViewport.setBounds(pal);
        impl_->palette.layoutFor(pal.getWidth() - impl_->paletteViewport.getScrollBarThickness());
    }
    impl_->viewport.setVisible(impl_->showInspector);
    if (impl_->showInspector) {
        impl_->viewport.setBounds(r.removeFromRight(px(t, "component.chrome.inspectorWidth")));
    }
    impl_->tabs.setBounds(r.removeFromTop(px(t, "component.chrome.tabHeight")));
    impl_->canvas.setBounds(r);
}

bool EditorView::keyPressed(const juce::KeyPress& key) { return impl_->keyPressed(key); }

}  // namespace ms::ui_juce
