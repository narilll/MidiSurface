#include "ms/ui_juce/editor/EditorView.h"

#include "EditorStyle.h"
#include "PageTabs.h"
#include "PaletteIcons.h"
#include "library/ExportFile.h"

#include "ms/presentation/chrome/Chrome.h"
#include "ms/presentation/editor/BindingEditorModel.h"
#include "ms/presentation/editor/EditorCanvasModel.h"
#include "ms/presentation/editor/EditorRules.h"
#include "ms/presentation/editor/InspectorModel.h"
#include "ms/presentation/library/LibraryModel.h"
#include "ms/ui_juce/chrome/Chrome.h"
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
    PaletteTile(const design::ResolvedTheme& theme, std::string title, std::string icon,
                Hooks hooks)
        : theme_(theme), title_(std::move(title)), icon_(std::move(icon)),
          hooks_(std::move(hooks)) {}

    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(0.5F);
        g.setColour(col(theme_, "color.surface.raised"));
        g.fillRoundedRectangle(r, estyle::num(theme_, "radius.lg"));
        g.setColour(col(theme_, "color.border.subtle"));
        g.drawRoundedRectangle(r, estyle::num(theme_, "radius.lg"),
                               estyle::num(theme_, "stroke.hairline"));
        // §12.2: the icon centred above its caption, the pair centred in the tile.
        const auto icon = estyle::num(theme_, "component.chrome.paletteIcon");
        const auto captionSize = estyle::num(theme_, "type.size.2xs");
        const auto captionH = std::ceil(captionSize * 2.4F);  // room for two lines
        const auto gap = estyle::num(theme_, "space.1");
        const auto top =
            std::max(gap, (static_cast<float>(getHeight()) - icon - gap - captionH) / 2);
        const auto secondary = col(theme_, "color.text.secondary");
        estyle::drawPaletteIcon(g, icon_,
                                {(static_cast<float>(getWidth()) - icon) / 2, top, icon, icon},
                                secondary, estyle::num(theme_, "stroke.regular"));
        g.setColour(secondary);
        g.setFont(estyle::font(theme_, "type.size.2xs"));
        g.drawFittedText(
            title_,
            juce::Rectangle<float>{0, top + icon + gap, static_cast<float>(getWidth()), captionH}
                .reduced(gap, 0)
                .toNearestInt(),
            juce::Justification::centredTop, 2);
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
    std::string icon_;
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
            label(text, {m, y, width_ / 2, sh}, "color.text.secondary");
            learnControls(false, lv, std::nullopt,
                          {width_ - m - px(theme_, "component.chrome.tabMinWidth"), y,
                           px(theme_, "component.chrome.tabMinWidth"), sh});
            y += sh + px(theme_, "space.1");
            return;
        }
        label(text, {m, y, width_ - (2 * m), sh}, "color.text.secondary");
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
        const auto apply = [this, index, w, notes = row.notes, keptMin = row.rangeMin] {
            if (dead_) {
                return;
            }
            pres::BindingEditorModel::Row r;
            r.notes = notes;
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
            // A keyboard-form row shows channel and velocity only (number and min stay).
            const auto channel = number(w->channel, "channel");
            const auto no = notes ? foundation::Result<int>(-1) : number(w->number, "number", -1);
            const auto min = notes ? foundation::Result<int>(keptMin) : number(w->min, "rangeMin");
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
        w->type = &combo(key("type"),
                         row.notes ? std::vector<std::string>{"note"}
                                   : std::vector<std::string>{"note", "cc", "programChange",
                                                              "pitchBend", "channelPressure"},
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
        if (row.notes) {
            pair("vel", "max", juce::String(row.rangeMax), w->max);
        } else {
            pair("no", "number", row.number < 0 ? juce::String() : juce::String(row.number),
                 w->number);
            pair("min", "min", juce::String(row.rangeMin), w->min);
            pair("max", "max", juce::String(row.rangeMax), w->max);
        }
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

    // Lays the tiles out in columns filling `width`; returns the height used.
    int layoutFor(int width) {
        const int tile = px(theme_, "component.chrome.paletteTile");
        const int gap = px(theme_, "space.2");
        const int cols = std::max(1, (width + gap) / (tile + gap));
        const int tw = (width - ((cols - 1) * gap)) / cols;
        int i = 0;
        for (auto& t : tiles) {
            t->setBounds((i % cols) * (tw + gap), (i / cols) * (tile + gap), tw, tile);
            ++i;
        }
        const int rows = (i + cols - 1) / cols;
        const int h = std::max(0, (rows * (tile + gap)) - gap);
        setSize(width, h);
        return h;
    }

private:
    const design::ResolvedTheme& theme_;
};

// A floating rounded panel (palette, inspector) with an optional caps header and footnote; its
// one content child is laid out by the owner inside contentArea().
class FloatingPanel final : public juce::Component {
public:
    FloatingPanel(const design::ResolvedTheme& theme, juce::String header, juce::String footnote)
        : theme_(theme), header_(std::move(header)), footnote_(std::move(footnote)) {}

    [[nodiscard]] juce::Rectangle<int> contentArea() const {
        auto r = getLocalBounds().reduced(px(theme_, "space.4"));
        if (header_.isNotEmpty()) {
            r.removeFromTop(px(theme_, "space.6") + px(theme_, "space.1"));
        }
        if (footnote_.isNotEmpty()) {
            r.removeFromBottom(px(theme_, "space.12"));
        }
        return r;
    }

    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(0.5F);
        const float radius = estyle::num(theme_, "component.chrome.panelRadius");
        g.setColour(col(theme_, "color.surface.chrome"));
        g.fillRoundedRectangle(r, radius);
        g.setColour(col(theme_, "color.border.default"));
        g.drawRoundedRectangle(r, radius, estyle::num(theme_, "stroke.hairline"));
        auto inner = getLocalBounds().reduced(px(theme_, "space.4"));
        if (header_.isNotEmpty()) {
            g.setColour(col(theme_, "color.text.secondary"));
            g.setFont(estyle::font(theme_, "type.size.xs"));
            g.drawText(header_, inner.removeFromTop(px(theme_, "space.6")),
                       juce::Justification::centredLeft, true);
        }
        if (footnote_.isNotEmpty()) {
            g.setColour(col(theme_, "color.text.tertiary"));
            g.setFont(estyle::font(theme_, "type.size.sm"));
            g.drawFittedText(footnote_, inner.removeFromBottom(px(theme_, "space.12")),
                             juce::Justification::centredLeft, 3);
        }
    }

private:
    const design::ResolvedTheme& theme_;
    juce::String header_, footnote_;
};

// A rounded group of buttons: the centred toolbar group (chrome capsule) and the selection
// action bar (overlay, UX-SEL-10). The owner adds the buttons and lays them out.
class ButtonGroup final : public juce::Component {
public:
    ButtonGroup(const design::ResolvedTheme& theme, const char* fill, const char* border, bool pill)
        : theme_(theme), fill_(fill), border_(border), pill_(pill) {}

    // Lays the visible buttons out left to right at their best widths; a separator gap after
    // every button in `separatorsAfter`. Returns the width used.
    int layout(const std::vector<juce::TextButton*>& buttons,
               const std::vector<juce::TextButton*>& separatorsAfter) {
        const int pad = px(theme_, "space.1");
        const int h = getHeight() - (2 * pad);
        int x = pad;
        separators_.clear();
        for (auto* b : buttons) {
            if (!b->isVisible()) {
                continue;
            }
            const int w = std::max(h, b->getBestWidthForHeight(h));
            b->setBounds(x, pad, w, h);
            x += w;
            if (std::find(separatorsAfter.begin(), separatorsAfter.end(), b) !=
                separatorsAfter.end()) {
                separators_.push_back(x + pad);
                x += 2 * pad;
            }
        }
        if (!separators_.empty() && separators_.back() == x - pad) {  // nothing follows it
            separators_.pop_back();
            x -= 2 * pad;
        }
        return x + pad;
    }

    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(0.5F);
        const float radius = pill_ ? r.getHeight() / 2 : estyle::num(theme_, "radius.lg");
        g.setColour(col(theme_, fill_));
        g.fillRoundedRectangle(r, radius);
        g.setColour(col(theme_, border_));
        g.drawRoundedRectangle(r, radius, estyle::num(theme_, "stroke.hairline"));
        const int inset = px(theme_, "space.2");
        for (const int x : separators_) {
            g.fillRect(x, inset, px(theme_, "stroke.hairline"), getHeight() - (2 * inset));
        }
    }

private:
    const design::ResolvedTheme& theme_;
    const char* fill_;
    const char* border_;
    bool pill_;
    std::vector<int> separators_;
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
                  onFrame();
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
        for (auto* b : {&library, &connections, &more}) {
            setLook(*b, "secondary");
            view.addAndMakeVisible(*b);
        }
        setLook(play, "primary");
        view.addAndMakeVisible(play);
        for (auto* b : groupButtons()) {
            setLook(*b, "ghost");
            group.addAndMakeVisible(*b);
        }
        view.addAndMakeVisible(group);
        for (auto* b : {&select, &grid, &paletteToggle, &inspectorToggle}) {
            b->setClickingTogglesState(true);
        }
        for (auto* b : {&dupAction, &learnAction, &deleteAction}) {
            setLook(*b, "ghost", "radius.md");
            selectionBar.addAndMakeVisible(*b);
        }
        learnAction.setColour(juce::TextButton::textColourOffId,
                              col(d.theme, "color.state.learnArmed"));
        deleteAction.setColour(juce::TextButton::textColourOffId,
                               col(d.theme, "palette.red.bright"));
        view.addChildComponent(selectionBar);
        paletteToggle.setToggleState(true, juce::dontSendNotification);
        inspectorToggle.setToggleState(true, juce::dontSendNotification);
        // Moving the focus first commits a field typed into but not yet committed.
        library.onClick = [this] { closeProject(); };
        undo.onClick = [this] { deps.facade.undo(); };
        redo.onClick = [this] { deps.facade.redo(); };
        select.onClick = [this] { canvasModel.setSelectMode(select.getToggleState()); };
        grid.onClick = [this] { canvasModel.setGridSnap(grid.getToggleState()); };
        paletteToggle.onClick = [this] {
            setPanels(paletteToggle.getToggleState(), showInspector);
        };
        inspectorToggle.onClick = [this] {
            setPanels(showPalette, inspectorToggle.getToggleState());
        };
        connections.onClick = [this] { showConnections(deps.facade, deps.theme, connections); };
        more.onClick = [this] { moreMenu(); };
        play.onClick = [this] {
            view.grabKeyboardFocus();
            deps.facade.enterPerformance();
        };
        dupAction.onClick = [this] { canvasModel.duplicate(); };
        learnAction.onClick = [this] { startLearn(); };
        deleteAction.onClick = [this] { canvasModel.deleteSelection(); };

        for (const auto& item : pres::paletteItems(d.types)) {
            PaletteTile::Hooks h;
            h.tap = [this, item] {
                canvasModel.addControl(item);
                view.grabKeyboardFocus();
            };
            h.drag = [this, title = item.title](const juce::MouseEvent& e) {
                dragPreview(title, e);
            };
            h.drop = [this, item](const juce::MouseEvent& e) { drop(item, e); };
            auto& t = *palette.tiles.emplace_back(
                std::make_unique<PaletteTile>(d.theme, item.title, item.icon, std::move(h)));
            palette.addAndMakeVisible(t);
        }
        paletteViewport.setViewedComponent(&palette, false);
        paletteViewport.setScrollBarsShown(true, false);
        paletteViewport.setScrollBarThickness(px(d.theme, "space.1"));
        palettePanel.addAndMakeVisible(paletteViewport);
        viewport.setViewedComponent(new juce::Component, true);
        viewport.setScrollBarsShown(true, false);
        viewport.setScrollBarThickness(px(d.theme, "space.1"));
        inspectorPanel.addAndMakeVisible(viewport);
        view.addAndMakeVisible(canvas);
        view.addAndMakeVisible(palettePanel);
        view.addAndMakeVisible(inspectorPanel);
        view.addAndMakeVisible(tabs);
        selectionBar.toFront(false);

        selConn = canvasModel.selectionChanged.connect([this] { triggerAsyncUpdate(); });
        facadeConn = deps.facade.changed.connect([this] { triggerAsyncUpdate(); });
        handleAsyncUpdate();
    }

    ~Impl() override { cancelPendingUpdate(); }

    std::vector<juce::TextButton*> groupButtons() {
        return {&undo, &redo, &select, &paletteToggle, &inspectorToggle, &grid};
    }

    // Once per frame: the selection bar follows the selection; the autosave text its state.
    void onFrame() {
        updateSelectionBar();
        const auto* saved =
            pres::saveState(deps.facade.hasUnsavedChanges(), deps.facade.saveFailing()).text;
        if (saved != shownSave) {
            shownSave = saved;
            view.repaint(titleArea);
        }
    }

    // UX-SEL-10: Duplicate, Learn (one control), Delete above the selection.
    void updateSelectionBar() {
        const auto& o = canvasModel.overlay();
        if (!o.selection || o.marquee) {
            selectionBar.setVisible(false);
            return;
        }
        learnAction.setVisible(canvasModel.selection().has_value());
        const int h = px(deps.theme, "component.chrome.rowHeight");
        selectionBar.setSize(selectionBar.getWidth(), h);
        const int w = selectionBar.layout({&dupAction, &learnAction, &deleteAction}, {});
        const auto r = pres::selectionBarRect(
            *o.selection, {static_cast<float>(w), static_cast<float>(h)},
            {0, 0, static_cast<float>(canvas.getWidth()), static_cast<float>(canvas.getHeight())},
            estyle::num(deps.theme, "space.2"));
        selectionBar.setBounds(toJuce(r).translated(canvas.getX(), canvas.getY()));
        selectionBar.setVisible(true);
    }

    // "…": the toolbar items that did not fit (UI_UX_SPEC §4.3), then Monitor, Settings, Export.
    void moreMenu() {
        juce::PopupMenu m;
        const auto overflow = [&m](juce::TextButton& b, const juce::String& name) {
            if (!b.isVisible()) {
                juce::PopupMenu::Item item(name);
                item.setEnabled(b.isEnabled());
                item.setTicked(b.getClickingTogglesState() && b.getToggleState());
                item.setAction([&b] { b.triggerClick(); });
                m.addItem(std::move(item));
            }
        };
        overflow(undo, "Undo");
        overflow(redo, "Redo");
        overflow(select, "Select");
        overflow(paletteToggle, "Controls");
        overflow(inspectorToggle, "Inspector");
        overflow(grid, "Snap");
        overflow(connections, "Connections");
        if (m.getNumItems() > 0) {
            m.addSeparator();
        }
        m.addItem("Monitor", [this] { showMonitor(deps, more); });
        m.addItem("Settings", [this] { showSettings(deps, more); });
        m.addItem(juce::String::fromUTF8("Export\xE2\x80\xA6"), [this] { exportProject(); });
        m.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(&more));
    }

    void exportProject() {  // UX-LIB-14 from Edit Mode: the saved current document
        static_cast<void>(deps.facade.saveNow());
        pres::LibraryModel lib{deps.facade};
        lib.refresh();
        if (const auto i = lib.indexOf(deps.facade.project().id)) {
            exportProjectFile(lib, *i, chooser, [this](const juce::String& message) {
                lastError = message.toStdString();
                triggerAsyncUpdate();
            });
        }
    }

    void closeProject() {
        view.grabKeyboardFocus();
        static_cast<void>(deps.facade.closeProject());  // a failure stays open with a notice
    }

    void setPanels(bool paletteShown, bool inspectorShown) {
        showPalette = paletteShown;
        showInspector = inspectorShown;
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

    void drop(const pres::PaletteItem& item, const juce::MouseEvent& e) {
        preview.reset();
        const auto p = e.getEventRelativeTo(&view).getPosition();
        if (canvas.getBounds().contains(p)) {
            const auto c = p - canvas.getPosition();
            canvasModel.addControlAt(item, {static_cast<float>(c.x), static_cast<float>(c.y)});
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
        setDot(connections, pres::linkColourToken(pres::linkState(deps.facade.inputStatus(),
                                                                  deps.facade.outputStatus())));
        view.repaint(titleArea);
        grid.setToggleState(canvasModel.gridSnap(), juce::dontSendNotification);
        select.setToggleState(canvasModel.selectMode(), juce::dontSendNotification);
        tabs.refresh();
        if (tabs.preferredWidth() != tabs.getWidth()) {
            view.resized();  // the page capsule grows or shrinks with its tabs
        }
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
            px(deps.theme, "component.chrome.inspectorWidth") - (2 * px(deps.theme, "space.4")) -
                viewport.getScrollBarThickness());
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
                showMonitor(deps, more);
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
                if (shift) {
                    exportProject();
                    return true;
                }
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
                showSettings(deps, more);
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
    juce::TextButton library{juce::String::fromUTF8("\xE2\x80\xB9  Projects")}, undo{"Undo"},
        redo{"Redo"}, select{"Select"}, grid{"Snap"}, paletteToggle{"Controls"},
        inspectorToggle{"Inspector"}, connections{"Connections"},
        more{juce::String::fromUTF8("\xE2\x80\xA6")},
        play{juce::String::fromUTF8("\xE2\x96\xBA  Play")}, dupAction{"Duplicate"},
        learnAction{"Learn"}, deleteAction{"Delete"};
    ButtonGroup group{deps.theme, "color.surface.chrome", "color.border.default", true};
    ButtonGroup selectionBar{deps.theme, "color.surface.overlay", "color.border.strong", false};
    FloatingPanel palettePanel{deps.theme, "CONTROLS",
                               "Tap to add in the middle, or drag onto the surface."};
    FloatingPanel inspectorPanel{deps.theme, "", ""};
    juce::Rectangle<int> titleArea;
    const char* shownSave = nullptr;
    std::unique_ptr<juce::FileChooser> chooser;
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
    if (!impl_) {
        return;
    }
    const auto& t = impl_->deps.theme;
    g.fillAll(col(t, "color.surface.sunken"));
    // Title and autosave state (UX-NOTE-09) next to the Projects button.
    auto r = impl_->titleArea;
    if (r.isEmpty() || impl_->deps.facade.mode() == application::Mode::library) {
        return;
    }
    const auto save =
        pres::saveState(impl_->deps.facade.hasUnsavedChanges(), impl_->deps.facade.saveFailing());
    g.setColour(col(t, "color.text.primary"));
    g.setFont(estyle::font(t, "type.size.lg", true));
    g.drawText(juce::String::fromUTF8(impl_->deps.facade.project().meta.name.c_str()),
               r.removeFromTop(r.getHeight() / 2 + px(t, "space.1")),
               juce::Justification::bottomLeft, true);
    g.setColour(col(t, save.colourToken));
    g.setFont(estyle::font(t, "type.size.xs"));
    g.drawText(juce::String::fromUTF8(save.text), r, juce::Justification::topLeft, true);
}

// Top bar (UI_UX_SPEC §4.1, §4.3): Projects, title, the centred group, Connections, "…", Play;
// items that do not fit go into "…". Floating palette and inspector, the canvas between them,
// page tabs in the bottom capsule.
void EditorView::resized() {
    if (!impl_) {
        return;  // Impl's constructor runs a first update before impl_ is set
    }
    auto& i = *impl_;
    const auto& t = i.deps.theme;
    const auto frame = screenFrameOf(*this, t);
    // Narrow windows (iPad portrait) start with the side panels hidden until toggled.
    if (!i.userToggled && getWidth() > 0) {
        const bool wide = getWidth() >= (2 * (px(t, "component.chrome.paletteWidth") +
                                              px(t, "component.chrome.inspectorWidth"))) -
                                            px(t, "component.chrome.paletteWidth");
        i.showPalette = i.showInspector = wide;
        i.paletteToggle.setToggleState(wide, juce::dontSendNotification);
        i.inspectorToggle.setToggleState(wide, juce::dontSendNotification);
    }

    const int h = px(t, "component.chrome.rowHeight");
    const int gap = px(t, "space.2");
    const int groupPad = px(t, "space.1");
    auto bar = toJuce(frame.topBar);
    bar = bar.withSizeKeepingCentre(bar.getWidth(), h);
    const auto best = [](juce::TextButton& b, int height) {
        return std::max(height, b.getBestWidthForHeight(height));
    };
    const int title =
        std::clamp(juce::GlyphArrangement::getStringWidthInt(
                       estyle::font(t, "type.size.lg", true),
                       juce::String::fromUTF8(i.deps.facade.mode() == application::Mode::library
                                                  ? ""
                                                  : i.deps.facade.project().meta.name.c_str())) +
                       1,
                   px(t, "component.chrome.tabMinWidth"), px(t, "component.chrome.paletteWidth"));
    // Items left to right with their UI_UX_SPEC §4.3 overflow priority; group items are
    // measured at the group's inner height.
    std::vector<juce::TextButton*> items{
        &i.library,         nullptr, &i.undo,        &i.redo, &i.select, &i.paletteToggle,
        &i.inspectorToggle, &i.grid, &i.connections, &i.play};
    const std::vector<int> priorities{1, 1, 2, 2, 3, 2, 2, 4, 3, 1};
    const int inner = h - (2 * groupPad);
    std::vector<float> widths;
    for (auto* b : items) {
        int w = title;
        if (b == &i.connections) {
            w = best(*b, h) + px(t, "component.chrome.statusDotDiameter") + gap;
        } else if (b == &i.library || b == &i.play) {
            w = best(*b, h) + gap;
        } else if (b != nullptr) {
            w = best(*b, inner);
        }
        widths.push_back(static_cast<float>(w));
    }
    const auto shown =
        pres::toolbarFit(widths, priorities, static_cast<float>(bar.getWidth()),
                         static_cast<float>(gap), static_cast<float>(h + (4 * groupPad)));
    for (std::size_t k = 0; k < items.size(); ++k) {
        if (items[k] != nullptr) {
            items[k]->setVisible(shown[k]);
        }
    }
    const auto width = [&](juce::TextButton& b) {
        const auto k =
            static_cast<std::size_t>(std::find(items.begin(), items.end(), &b) - items.begin());
        return static_cast<int>(widths[k]);
    };

    i.library.setBounds(bar.removeFromLeft(width(i.library)));
    bar.removeFromLeft(gap + groupPad);
    i.titleArea = bar.removeFromLeft(title);
    bar.removeFromLeft(gap);
    i.play.setBounds(bar.removeFromRight(width(i.play)));
    bar.removeFromRight(gap);
    i.more.setBounds(bar.removeFromRight(h));
    bar.removeFromRight(gap);
    if (i.connections.isVisible()) {
        i.connections.setBounds(bar.removeFromRight(width(i.connections)));
        bar.removeFromRight(gap);
    }
    i.group.setSize(bar.getWidth(), h);
    const int gw = i.group.layout(i.groupButtons(), {&i.redo});
    const auto centred = (getWidth() / 2) - (gw / 2);
    i.group.setBounds(std::clamp(centred, bar.getX(), std::max(bar.getX(), bar.getRight() - gw)),
                      bar.getY(), gw, h);
    bool anyGroup = false;
    for (auto* b : i.groupButtons()) {
        anyGroup = anyGroup || b->isVisible();
    }
    i.group.setVisible(anyGroup);

    auto area = toJuce(frame.body);
    const int panelGap = px(t, "space.4");
    i.palettePanel.setVisible(i.showPalette);
    if (i.showPalette) {
        i.palettePanel.setBounds(area.removeFromLeft(px(t, "component.chrome.paletteWidth")));
        area.removeFromLeft(panelGap);
        const auto c = i.palettePanel.contentArea();
        i.paletteViewport.setBounds(c);
        if (i.palette.layoutFor(c.getWidth()) > c.getHeight()) {
            i.palette.layoutFor(c.getWidth() - i.paletteViewport.getScrollBarThickness());
        }
    }
    i.inspectorPanel.setVisible(i.showInspector);
    if (i.showInspector) {
        i.inspectorPanel.setBounds(area.removeFromRight(px(t, "component.chrome.inspectorWidth")));
        area.removeFromRight(panelGap);
        i.viewport.setBounds(i.inspectorPanel.contentArea());
    }
    i.canvas.setBounds(area);
    const auto bottom = toJuce(frame.bottomBar);
    i.tabs.setBounds(bottom.withSizeKeepingCentre(
        std::min(bottom.getWidth(), i.tabs.preferredWidth()), bottom.getHeight()));
    i.updateSelectionBar();
    repaint();
}

bool EditorView::keyPressed(const juce::KeyPress& key) { return impl_->keyPressed(key); }

}  // namespace ms::ui_juce
