#include "ms/ui_juce/editor/EditorView.h"

#include "EditorStyle.h"
#include "PageTabs.h"
#include "PaletteIcons.h"
#include "library/ExportFile.h"

#include "ms/model/Operations.h"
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

#include <juce_gui_extra/juce_gui_extra.h>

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
        renderScene(g, model_.scene(), &backdrop_);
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
    BackdropCache backdrop_;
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
                std::string section, Hooks hooks)
        : theme_(theme), title_(std::move(title)), icon_(std::move(icon)),
          section_(std::move(section)), hooks_(std::move(hooks)) {}

    [[nodiscard]] const std::string& section() const { return section_; }

    // A cell of the ruled matrix (the list draws the rules): the miniature control above its
    // caps caption (§12.2); pressed while held.
    void paint(juce::Graphics& g) override {
        if (isMouseButtonDown()) {
            g.setColour(col(theme_, "color.surface.pressed"));
            g.fillRect(getLocalBounds());
        }
        const auto icon = estyle::num(theme_, "component.chrome.paletteIcon");
        const auto caption = legendFont(theme_, "type.size.2xs");
        const auto captionH = std::ceil(caption.getHeight());
        const auto gap = estyle::num(theme_, "space.2");
        const auto top =
            std::max(gap, (static_cast<float>(getHeight()) - icon - gap - captionH) / 2);
        estyle::drawPaletteIcon(
            g, icon_, {(static_cast<float>(getWidth()) - icon) / 2, top, icon, icon},
            col(theme_, "color.text.secondary"), estyle::num(theme_, "stroke.regular"));
        g.setColour(col(theme_, "color.text.primary"));
        g.setFont(caption);
        g.drawFittedText(
            juce::String::fromUTF8(title_.c_str()).toUpperCase(),
            juce::Rectangle<float>{0, top + icon + gap, static_cast<float>(getWidth()), captionH}
                .reduced(estyle::num(theme_, "space.1"), 0)
                .toNearestInt(),
            juce::Justification::centredTop, 1, 0.8F);
    }
    void mouseDown(const juce::MouseEvent& /*event*/) override {
        dragging_ = false;
        repaint();
    }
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
        repaint();
    }

private:
    const design::ResolvedTheme& theme_;
    std::string title_;
    std::string icon_;
    std::string section_;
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

// MIDI LEARN (§12.3): a dashed outline and caps legend in color.state.learnArmed.
class LearnButton : public juce::TextButton {
public:
    LearnButton(const design::ResolvedTheme& theme, const juce::String& text)
        : juce::TextButton(text), theme_(theme) {}
    void paintButton(juce::Graphics& g, bool highlighted, bool down) override {
        const auto violet = col(theme_, "color.state.learnArmed");
        if (highlighted || down) {
            g.setColour(col(theme_, "color.surface.pressed"));
            g.fillRect(getLocalBounds());
        }
        juce::Path outline;
        outline.addRectangle(getLocalBounds().toFloat().reduced(0.5F));
        juce::Path dashed;
        const std::array<float, 2> dash{estyle::num(theme_, "space.1"),
                                        estyle::num(theme_, "space.half") + 1};
        juce::PathStrokeType{estyle::num(theme_, "stroke.hairline")}.createDashedStroke(
            dashed, outline, dash.data(), static_cast<int>(dash.size()));
        g.setColour(violet);
        g.fillPath(dashed);
        g.setFont(legendFont(theme_, "type.size.xs"));
        g.drawText(getButtonText(), getLocalBounds(), juce::Justification::centred, false);
    }

private:
    const design::ResolvedTheme& theme_;
};

// A colour swatch of the inspector: the slot's base colour; chosen = an ivory ring outside a
// graphite gap.
class Swatch : public juce::TextButton {
public:
    Swatch(const design::ResolvedTheme& theme, const std::string& slot, bool chosen)
        : theme_(theme), token_("palette." + slot + ".base"), chosen_(chosen) {
        setTitle(juce::String::fromUTF8(slot.c_str()));
    }
    void paintButton(juce::Graphics& g, bool /*highlighted*/, bool /*down*/) override {
        auto r = getLocalBounds().toFloat();
        const float ring = estyle::num(theme_, "stroke.emphasis");
        if (chosen_) {
            g.setColour(col(theme_, "color.text.primary"));
            g.drawRoundedRectangle(r.reduced(ring / 2), estyle::num(theme_, "radius.sm"), ring);
            r = r.reduced(ring * 2);
        }
        g.setColour(col(theme_, token_.c_str()));
        g.fillRoundedRectangle(r, estyle::num(theme_, "radius.sm"));
    }

private:
    const design::ResolvedTheme& theme_;
    std::string token_;
    bool chosen_;
};

// The page colour popup: a colour selector and a DEFAULT button. The colour is committed as one
// edit when the popup closes (not on every drag step).
class ColourPopup final : public juce::Component, private juce::ChangeListener {
public:
    ColourPopup(const design::ResolvedTheme& theme, juce::Colour initial,
                std::function<void(const std::string&)> commit)
        : selector_(juce::ColourSelector::showColourspace | juce::ColourSelector::showSliders, 4,
                    0),
          commit_(std::move(commit)) {
        const int w = px(theme, "component.chrome.inspectorWidth");
        const int h = px(theme, "component.chrome.inputHeight");
        const int m = px(theme, "space.2");
        selector_.setCurrentColour(initial, juce::dontSendNotification);
        selector_.addChangeListener(this);
        selector_.setBounds(0, 0, w, w);
        addAndMakeVisible(selector_);
        reset_.setButtonText("DEFAULT");
        reset_.setBounds(m, w + m, w - (2 * m), h);
        reset_.onClick = [this] {
            changed_ = false;
            commit_("");
            if (auto* box = findParentComponentOfClass<juce::CallOutBox>()) {
                box->dismiss();
            }
        };
        addAndMakeVisible(reset_);
        setSize(w, w + h + (2 * m));
    }
    ~ColourPopup() override {
        selector_.removeChangeListener(this);
        if (changed_) {
            commit_("#" + selector_.getCurrentColour().toDisplayString(false).toStdString());
        }
    }

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { changed_ = true; }

    juce::ColourSelector selector_;
    juce::TextButton reset_;
    std::function<void(const std::string&)> commit_;
    bool changed_ = false;
};

// The page colour field: a well showing the colour (or "Default"); a tap opens the popup.
class ColourWell : public juce::TextButton {
public:
    ColourWell(const design::ResolvedTheme& theme, const std::string& hex) : theme_(theme) {
        if (hex.size() == 7) {
            colour_ = toColour({channel(hex, 1), channel(hex, 3), channel(hex, 5), 255});
            custom_ = true;
        }
        setTitle("Page colour");
    }
    static std::uint8_t channel(const std::string& hex, std::size_t at) {
        return static_cast<std::uint8_t>(std::stoi(hex.substr(at, 2), nullptr, 16));
    }
    [[nodiscard]] juce::Colour colour() const {
        return custom_ ? colour_ : col(theme_, "color.surface.base");
    }
    void paintButton(juce::Graphics& g, bool /*highlighted*/, bool /*down*/) override {
        const auto r = getLocalBounds().toFloat().reduced(estyle::num(theme_, "stroke.hairline"));
        g.setColour(colour());
        g.fillRoundedRectangle(r, estyle::num(theme_, "radius.sm"));
        g.setColour(col(theme_, "color.border.control"));
        g.drawRoundedRectangle(r, estyle::num(theme_, "radius.sm"),
                               estyle::num(theme_, "stroke.hairline"));
        if (!custom_) {
            g.setColour(col(theme_, "color.text.secondary"));
            g.setFont(legendFont(theme_, "type.size.xs"));
            g.drawText("DEFAULT", getLocalBounds(), juce::Justification::centred, false);
        }
    }

private:
    const design::ResolvedTheme& theme_;
    juce::Colour colour_;
    bool custom_ = false;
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
        std::function<void()> chooseImage;              // the page image file chooser
    };
    struct Content {
        std::string title;
        std::string subtitle;  // "KNOB · ID macro-3"; "" for the project or several controls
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
        title(c.title, c.subtitle, y);
        // Sections (§12.3): the name, then position, properties, style, MIDI.
        const char* current = nullptr;  // the project's fields need no legend under its title
        for (std::size_t k = 0; k < c.fields.size(); ++k) {
            const auto& f = c.fields[k];
            const char* want = current;
            if (c.hasControl) {
                want = f.key == "name" ? "CONTROL"
                       : f.key == "x" || f.key == "y" || f.key == "width" || f.key == "height"
                           ? "POSITION"
                       : f.key == "style.color" ? "STYLE"
                                                : "PROPERTIES";
            }
            if (want != current) {
                current = want;
                section(current, y);
            }
            // X with Y, W with H: two to a row.
            if ((f.key == "x" || f.key == "width") && k + 1 < c.fields.size()) {
                addFieldPair(f, c.fields[k + 1], y);
                ++k;
                continue;
            }
            if (f.key == "style.color") {
                addSwatches(f, y);
                continue;
            }
            if (!c.hasControl && f.key.starts_with("page.background.")) {
                if (current == nullptr) {
                    current = "PAGE";
                    section(current, y);
                }
                if (f.key == "page.background.color") {
                    addBackgroundColour(f, y);
                    continue;
                }
                if (f.key == "page.background.image") {
                    if (hooks_.chooseImage) {  // none when hosted (document picker)
                        addBackgroundImage(f, y);
                    }
                    continue;
                }
                if (f.key == "page.background.dim") {
                    addDim(f, y);
                    continue;
                }
            }
            addField(f, y);
        }
        if (c.hasControl) {
            section("MIDI", y);
            for (std::size_t i = 0; i < c.rows.size(); ++i) {
                addBindingRow(i, c.rows[i], c.learn, y);
            }
            const int ih = px(theme_, "component.chrome.inputHeight");
            button("ADD BINDING", {m, y, (width_ - (2 * m)) / 2 - px(theme_, "space.1"), ih},
                   [this] { report(hooks_.addRow()); });
            if (!(c.learn.armed && !c.learn.row)) {
                learnButton("MIDI LEARN",
                            {m + ((width_ - (2 * m)) / 2) + px(theme_, "space.1"), y,
                             (width_ - (2 * m)) / 2 - px(theme_, "space.1"), ih},
                            std::nullopt);
                y += px(theme_, "component.chrome.rowHeight");
            } else {
                y += px(theme_, "component.chrome.rowHeight");
                learnControls(true, c.learn, std::nullopt, {m, y, width_ - (2 * m), ih});
                y += px(theme_, "component.chrome.rowHeight");
            }
        }
        if (!c.error.empty()) {
            auto& l = label(c.error, {m, y, width_ - (2 * m), sh + px(theme_, "space.2")},
                            "palette.amber.base");
            l.setMinimumHorizontalScale(1.F);
            y += sh + (2 * m);
        }
        setSize(width_, y + m);
    }

    // Section legends with their rules (§12.3).
    void paint(juce::Graphics& g) override {
        const auto f = legendFont(theme_, "type.size.2xs");
        g.setFont(f);
        const int m = px(theme_, "space.2");
        for (const auto& [y, text] : sections_) {
            const int tw = textWidth(f, text);
            const juce::Rectangle<int> r{m, y, width_ - (2 * m),
                                         px(theme_, "component.chrome.sectionHeaderHeight")};
            g.setColour(col(theme_, "color.text.secondary"));
            g.drawText(text, r.withWidth(tw), juce::Justification::centredLeft, false);
            g.setColour(col(theme_, "color.border.default"));
            g.fillRect(r.getX() + tw + px(theme_, "space.3"), r.getCentreY(),
                       std::max(0, r.getWidth() - tw - px(theme_, "space.3")),
                       px(theme_, "stroke.hairline"));
        }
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
        setLook(t, "secondary");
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
            learnButton("LEARN", b.withWidth(bw), row);
            return;
        }
        auto r = b;
        button("CANCEL", r.removeFromRight(bw), [this] {
            hooks_.cancelLearn();
            hooks_.changed();
        });
        const bool noInput = lv.text == "No MIDI input connected";
        if (noInput && hooks_.connections) {  // none when hosted
            button(juce::String::fromUTF8("CONNECTIONS…"),
                   r.removeFromRight(bw + px(theme_, "space.4")),
                   [this] { hooks_.connections(*this); });
        }
        label(lv.text, r, "color.state.learnArmed", "type.size.xs");
    }

    // MIDI LEARN (UX-LEARN-01): a dashed violet outline, violet caps.
    void learnButton(const juce::String& text, juce::Rectangle<int> b,
                     std::optional<std::size_t> row) {
        auto& t = *buttons_.emplace_back(std::make_unique<ScrollSafe<LearnButton>>(theme_, text));
        t.setBounds(b);
        t.onClick = [this, row] {
            if (!dead_) {
                report(hooks_.learn(row));
            }
        };
        addAndMakeVisible(t);
    }

    // Control name in the title face, type and id under it in mono.
    void title(const std::string& text, const std::string& subtitle, int& y) {
        const int m = px(theme_, "space.2");
        auto& l = label(juce::String::fromUTF8(text.c_str()),
                        {m, y, width_ - (2 * m), px(theme_, "space.8")}, "color.text.primary");
        l.setFont(toFont({theme_.number("type.size.xl"), presentation::FontWeight::semibold}));
        l.setBorderSize({});
        y += px(theme_, "space.8");
        if (!subtitle.empty()) {
            auto& sub =
                label(juce::String::fromUTF8(subtitle.c_str()),
                      {m, y, width_ - (2 * m), px(theme_, "space.4")}, "color.text.tertiary");
            sub.setFont(valueFont(theme_, "type.size.2xs"));
            sub.setBorderSize({});
            y += px(theme_, "space.4");
        }
        y += px(theme_, "space.2");
    }

    void section(const char* text, int& y) {
        sections_.emplace_back(y, juce::String(text));
        y += px(theme_, "component.chrome.sectionHeaderHeight") + px(theme_, "space.1");
    }

    // Text editor committing on return and focus loss when the text changed.
    juce::TextEditor& textBox(std::string key, const juce::String& text, juce::Rectangle<int> b,
                              std::function<void(const juce::String&)> commit, bool mono = true) {
        auto& e = *editors_.emplace_back(std::make_unique<juce::TextEditor>());
        focusables_.emplace_back(std::move(key), &e);
        estyle::styleEditor(e, theme_);
        if (mono) {
            e.setFont(valueFont(theme_, "type.size.xs"));
        }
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
                          std::function<void(const juce::String&)> commit,
                          const std::vector<std::string>& labels = {}) {
        auto& c = *combos_.emplace_back(std::make_unique<juce::ComboBox>());
        focusables_.emplace_back(std::move(key), &c);
        estyle::styleCombo(c, theme_);
        int id = 1;
        for (const auto& it : items) {
            c.addItem(labels.size() == items.size() ? labels[static_cast<std::size_t>(id - 1)] : it,
                      id);
            if (it == current) {
                c.setSelectedId(id, juce::dontSendNotification);
            }
            ++id;
        }
        c.setBounds(b);
        c.onChange = [this, &c, items, commit = std::move(commit)] {
            if (!dead_) {  // the id of the chosen item (the text is its label)
                const auto at = static_cast<std::size_t>(c.getSelectedId() - 1);
                commit(at < items.size() ? juce::String(items[at]) : c.getText());
            }
        };
        addAndMakeVisible(c);
        return c;
    }

    void addField(const Field& f, int& y) {
        const int m = px(theme_, "space.2");
        const int ih = px(theme_, "component.chrome.inputHeight");
        const int labelW = (width_ - (2 * m)) * 2 / 5;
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
            t.setColour(juce::ToggleButton::tickColourId, col(theme_, "color.text.primary"));
            t.setColour(juce::ToggleButton::tickDisabledColourId,
                        col(theme_, "color.border.control"));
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
            if (f.choices.size() <= 3) {  // the label above, the options across the panel
                segmented(f.choices, f.value, {m, y + ih, width_ - (2 * m), ih}, commit,
                          f.choiceLabels);
                y += ih;
            } else {
                combo("field:" + f.key, f.choices, f.value, b, commit, f.choiceLabels);
            }
            break;
        case Field::Kind::text:
            textBox("field:" + f.key, f.value, b, commit, false);
            break;
        case Field::Kind::number:
        case Field::Kind::integer:
            textBox("field:" + f.key, f.value, b, commit);
            break;
        }
        y += px(theme_, "component.chrome.rowHeight");
    }

    // Two short number fields on one row: "X [ ] Y [ ]".
    void addFieldPair(const Field& a, const Field& b, int& y) {
        const int m = px(theme_, "space.2");
        const int g = px(theme_, "space.3");
        const int ih = px(theme_, "component.chrome.inputHeight");
        const int half = (width_ - (2 * m) - g) / 2;
        const int lw = px(theme_, "space.6");
        int x = m;
        for (const auto* f : {&a, &b}) {
            label(f->label, {x, y, lw, ih}, "color.text.secondary");
            textBox("field:" + f->key, f->value, {x + lw, y, half - lw, ih},
                    [this, key = f->key](const juce::String& v) {
                        report(hooks_.setField(key, v.toStdString()));
                    });
            x += half + g;
        }
        y += px(theme_, "component.chrome.rowHeight");
    }

    // A segmented control (§12.3): one option lit ivory; a tap commits the option.
    void segmented(const std::vector<std::string>& options, const std::string& current,
                   juce::Rectangle<int> b, std::function<void(const juce::String&)> commit,
                   const std::vector<std::string>& labels = {}) {
        const int n = static_cast<int>(options.size());
        const int line = px(theme_, "stroke.hairline");
        for (int k = 0; k < n; ++k) {
            const auto& o = options[static_cast<std::size_t>(k)];
            const int x0 = b.getX() + (b.getWidth() * k / n);
            const int x1 = b.getX() + (b.getWidth() * (k + 1) / n);
            auto& t = *buttons_.emplace_back(std::make_unique<ScrollSafe<juce::TextButton>>(
                o == "inout" ? juce::String("IN+OUT")
                             : juce::String::fromUTF8((labels.size() == options.size()
                                                           ? labels[static_cast<std::size_t>(k)]
                                                           : o)
                                                          .c_str())
                                   .toUpperCase()));
            setLook(t, o == current ? "primary" : "secondary");
            t.setBounds(x0 - (k > 0 ? line : 0), b.getY(), x1 - x0 + (k > 0 ? line : 0),
                        b.getHeight());
            t.onClick = [this, o, commit] {
                if (!dead_) {
                    commit(juce::String::fromUTF8(o.c_str()));
                }
            };
            addAndMakeVisible(t);
        }
    }

    int labelWidth() const { return (width_ - (2 * px(theme_, "space.2"))) * 2 / 5; }

    void addBackgroundColour(const Field& f, int& y) {
        const int m = px(theme_, "space.2");
        const int ih = px(theme_, "component.chrome.inputHeight");
        label(f.label, {m, y, labelWidth(), ih}, "color.text.secondary");
        auto& well =
            *wells_.emplace_back(std::make_unique<ScrollSafe<ColourWell>>(theme_, f.value));
        well.setBounds(m + labelWidth(), y, width_ - (2 * m) - labelWidth(), ih);
        well.onClick = [this, &well, key = f.key] {
            if (dead_) {
                return;
            }
            // The popup outlives a rebuild of the panel, so it holds copies of the hooks.
            auto popup = std::make_unique<ColourPopup>(
                theme_, well.colour(),
                [set = hooks_.setField, error = hooks_.error, changed = hooks_.changed,
                 key](const std::string& v) {
                    const auto r = set(key, v);
                    error(r.ok() ? std::string{} : r.error().message);
                    changed();
                });
            juce::CallOutBox::launchAsynchronously(std::move(popup), well.getScreenBounds(),
                                                   nullptr);
        };
        addAndMakeVisible(well);
        y += px(theme_, "component.chrome.rowHeight");
    }

    void addBackgroundImage(const Field& f, int& y) {
        const int m = px(theme_, "space.2");
        const int ih = px(theme_, "component.chrome.inputHeight");
        const int g = px(theme_, "space.1");
        label(f.label, {m, y, labelWidth(), ih}, "color.text.secondary");
        auto r = juce::Rectangle<int>{m + labelWidth(), y, width_ - (2 * m) - labelWidth(), ih};
        const bool has = f.value == "set";
        const int half = (r.getWidth() - g) / 2;
        button(juce::String::fromUTF8("CHOOSE\xE2\x80\xA6"), has ? r.removeFromLeft(half) : r,
               [this] { hooks_.chooseImage(); });
        if (has) {
            r.removeFromLeft(g);
            button("REMOVE", r, [this, key = f.key] { report(hooks_.setField(key, "")); });
        }
        y += px(theme_, "component.chrome.rowHeight");
    }

    // Dim 0-100 %: a slider committing when the drag ends.
    void addDim(const Field& f, int& y) {
        const int m = px(theme_, "space.2");
        const int ih = px(theme_, "component.chrome.inputHeight");
        label(f.label, {m, y, labelWidth(), ih}, "color.text.secondary");
        auto& sl = *sliders_.emplace_back(std::make_unique<juce::Slider>(
            juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight));
        sl.setRange(0, 100, 1);
        sl.setValue(std::stod(f.value), juce::dontSendNotification);
        sl.setTextValueSuffix(" %");
        sl.setColour(juce::Slider::trackColourId, col(theme_, "color.accent.default"));
        sl.setColour(juce::Slider::thumbColourId, col(theme_, "color.text.primary"));
        sl.setColour(juce::Slider::textBoxTextColourId, col(theme_, "color.text.primary"));
        sl.setColour(juce::Slider::textBoxOutlineColourId,
                     col(theme_, "color.surface.base").withAlpha(0.F));
        sl.setBounds(m + labelWidth(), y, width_ - (2 * m) - labelWidth(), ih);
        sl.onDragEnd = [this, &sl, key = f.key] {
            if (!dead_) {
                report(hooks_.setField(key, std::to_string(juce::roundToInt(sl.getValue()))));
            }
        };
        addAndMakeVisible(sl);
        y += px(theme_, "component.chrome.rowHeight");
    }

    // The colour slots as swatches, seven to a row, the chosen one ringed; its name below.
    void addSwatches(const Field& f, int& y) {
        const int m = px(theme_, "space.2");
        const int g = px(theme_, "space.2");
        const int cols = 7;
        const int size = (width_ - (2 * m) - ((cols - 1) * g)) / cols;
        int k = 0;
        for (const auto& slot : f.choices) {
            if (slot == "default") {
                continue;  // the default is amber; "default" stays when nothing is picked
            }
            auto& t = *buttons_.emplace_back(
                std::make_unique<ScrollSafe<Swatch>>(theme_, slot, slot == f.value));
            t.setBounds(m + ((k % cols) * (size + g)), y + ((k / cols) * (size + g)), size, size);
            t.onClick = [this, slot, key = f.key] {
                if (!dead_) {
                    report(hooks_.setField(key, slot));
                }
            };
            addAndMakeVisible(t);
            ++k;
        }
        y += ((k + cols - 1) / cols) * (size + g);
        const auto name = juce::String::fromUTF8(f.value.c_str());
        label(name.substring(0, 1).toUpperCase() + name.substring(1),
              {m, y, width_ - (2 * m), px(theme_, "space.6")}, "color.text.secondary");
        y += px(theme_, "space.8");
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
            const auto d = w->direction;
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
        // Line 1: source, type, remove.
        const int srcW = width_ * 3 / 10;
        const int rmW = ih;
        const int typeW = width_ - (2 * m) - srcW - rmW - (2 * g);
        int x = m;
        w->source = &combo(key("source"), sources_, row.source, {x, y, srcW, ih}, onText);
        x += srcW + g;
        w->direction = dirName;
        w->type = &combo(key("type"),
                         row.notes ? std::vector<std::string>{"note"}
                                   : std::vector<std::string>{"note", "cc", "programChange",
                                                              "pitchBend", "channelPressure"},
                         row.type, {x, y, typeW, ih}, onText);
        x += typeW + g;
        button(juce::String::fromUTF8("\xC3\x97"), {x, y, rmW, ih},
               [this, index] { report(hooks_.removeRow(index)); });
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
        // Line 3: direction, then learn (or the learn status across the row).
        const bool armedHere = lv.armed && lv.row && *lv.row == index;
        if (armedHere) {
            learnControls(true, lv, index, {m, y, width_ - (2 * m), ih});
        } else {
            const int bwLearn = px(theme_, "component.chrome.tabMinWidth");
            segmented({"in", "out", "inout"}, dirName, {m, y, width_ - (2 * m) - bwLearn - g, ih},
                      [w, apply](const juce::String& d) {
                          w->direction = d;
                          apply();
                      });
            learnControls(false, lv, index, {width_ - m - bwLearn, y, bwLearn, ih});
        }
        y += lineH + px(theme_, "space.2");
        widgets_.push_back(std::move(w));
    }

    struct Widgets {
        juce::ComboBox *source = nullptr, *type = nullptr;
        juce::String direction;  // "in", "out", "inout": the segmented control below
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
    std::vector<std::unique_ptr<juce::Slider>> sliders_;
    std::vector<std::unique_ptr<ColourWell>> wells_;
    std::vector<std::shared_ptr<Widgets>> widgets_;
    std::vector<std::pair<std::string, juce::Component*>> focusables_;
    std::vector<std::pair<int, juce::String>> sections_;
};

// The palette (§12.2): per section a caps legend with a rule, then its tiles as a ruled matrix of
// two columns; inside a viewport content component.
class PaletteList final : public juce::Component {
public:
    explicit PaletteList(const design::ResolvedTheme& theme) : theme_(theme) {}
    // Impl fills and reads the tile list.
    // NOLINTNEXTLINE(cppcoreguidelines-non-private-member-variables-in-classes,misc-non-private-member-variables-in-classes)
    std::vector<std::unique_ptr<PaletteTile>> tiles;

    // Lays the sections out filling `width`; returns the height used.
    int layoutFor(int width) {
        const int cell = px(theme_, "component.chrome.paletteTile");
        const int head = px(theme_, "space.8");
        const int cols = 2;
        const int cw = width / cols;
        sections_.clear();
        int y = 0;
        for (std::size_t i = 0; i < tiles.size();) {
            const auto& name = tiles[i]->section();
            Section sec{juce::String(name), y, {}};
            y += head;
            int k = 0;
            for (; i < tiles.size() && tiles[i]->section() == name; ++i, ++k) {
                tiles[i]->setBounds((k % cols) * cw, y + ((k / cols) * cell), cw, cell);
            }
            const int rows = (k + cols - 1) / cols;
            sec.grid = {0, y, cw * cols, rows * cell};
            y += (rows * cell) + px(theme_, "space.2");
            sections_.push_back(std::move(sec));
        }
        setSize(width, y);
        return y;
    }

    void paint(juce::Graphics& g) override {
        const int head = px(theme_, "space.8");
        const int line = px(theme_, "stroke.hairline");
        g.setFont(legendFont(theme_, "type.size.2xs"));
        for (const auto& sec : sections_) {
            const juce::Rectangle<int> h{0, sec.y, getWidth(), head};
            const int tw = textWidth(g.getCurrentFont(), sec.name);
            g.setColour(col(theme_, "color.text.secondary"));
            g.drawText(sec.name, h.withWidth(tw), juce::Justification::centredLeft, false);
            g.setColour(col(theme_, "color.border.default"));
            g.fillRect(tw + px(theme_, "space.3"), h.getCentreY(),
                       std::max(0, getWidth() - tw - px(theme_, "space.3")), line);
            // the ruled matrix: outer frame and inner lines, empty cells included
            const auto r = sec.grid;
            g.drawRect(r, line);
            const int cw = r.getWidth() / 2;
            g.fillRect(r.getX() + cw, r.getY(), line, r.getHeight());
            const int cell = px(theme_, "component.chrome.paletteTile");
            for (int y = r.getY() + cell; y < r.getBottom() - 1; y += cell) {
                g.fillRect(r.getX(), y, r.getWidth(), line);
            }
        }
    }

private:
    struct Section {
        juce::String name;
        int y = 0;
        juce::Rectangle<int> grid;
    };
    const design::ResolvedTheme& theme_;
    std::vector<Section> sections_;
};

// A side panel (palette, inspector): a flat chrome strip from the top strip to the bottom edge,
// a printed rule along its inner edge (DESIGN_SYSTEM §12.2, §12.3); its one content child is laid
// out by the owner inside contentArea().
class SidePanel final : public juce::Component {
public:
    SidePanel(const design::ResolvedTheme& theme, bool ruleOnRight)
        : theme_(theme), ruleOnRight_(ruleOnRight) {}

    [[nodiscard]] juce::Rectangle<int> contentArea() const {
        return getLocalBounds().reduced(px(theme_, "space.3"), px(theme_, "space.2"));
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(col(theme_, "color.surface.chrome"));
        g.setColour(col(theme_, "color.border.default"));
        const int line = px(theme_, "stroke.hairline");
        g.fillRect(ruleOnRight_ ? getWidth() - line : 0, 0, line, getHeight());
    }

private:
    const design::ResolvedTheme& theme_;
    bool ruleOnRight_;
};

// A group of buttons: the centred toolbar group (flat, fill nullptr) and the selection action
// bar (overlay, UX-SEL-10). The owner adds the buttons and lays them out.
class ButtonGroup final : public juce::Component {
public:
    ButtonGroup(const design::ResolvedTheme& theme, const char* fill, const char* border, bool pill)
        : theme_(theme), fill_(fill), border_(border), pill_(pill) {}

    // Lays the visible buttons out left to right at their best widths; a separator gap after
    // every button in `separatorsAfter`. Returns the width used.
    int layout(const std::vector<juce::TextButton*>& buttons,
               const std::vector<juce::TextButton*>& separatorsAfter) {
        const int pad = fill_ != nullptr ? px(theme_, "space.1") : 0;  // inside the capsule
        const int sep = px(theme_, "space.2");                         // each side of a separator
        const int h = getHeight() - (2 * pad);
        int x = pad;
        separators_.clear();
        for (auto* b : buttons) {
            if (!b->isVisible()) {
                continue;
            }
            const int w = fill_ != nullptr ? std::max(h, b->getBestWidthForHeight(h))
                                           : b->getBestWidthForHeight(h) - h + (3 * sep);
            b->setBounds(x, pad, w, h);
            x += w;
            if (std::find(separatorsAfter.begin(), separatorsAfter.end(), b) !=
                separatorsAfter.end()) {
                separators_.push_back(x + sep);
                x += 2 * sep;
            }
        }
        if (!separators_.empty() && separators_.back() == x - sep) {  // nothing follows it
            separators_.pop_back();
            x -= 2 * sep;
        }
        return x + pad;
    }

    void paint(juce::Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(0.5F);
        const float radius = pill_ ? r.getHeight() / 2 : estyle::num(theme_, "radius.lg");
        if (fill_ != nullptr) {  // none: the strip's flat button row
            g.setColour(col(theme_, fill_));
            g.fillRoundedRectangle(r, radius);
        }
        g.setColour(col(theme_, border_));
        if (fill_ != nullptr) {
            g.drawRoundedRectangle(r, radius, estyle::num(theme_, "stroke.hairline"));
        }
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
          canvasModel(mdeps), inspector(d.facade, d.types, d.theme),
          bindings(d.facade, d.types, d.hosted),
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
        for (auto* b : {&library, &more}) {
            setLook(*b, "secondary");
            view.addAndMakeVisible(*b);
        }
        view.addAndMakeVisible(connections);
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
        play.getProperties().set("ms.playIcon", true);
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
            auto& t = *palette.tiles.emplace_back(std::make_unique<PaletteTile>(
                d.theme, item.title, item.icon, item.section, std::move(h)));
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
        updateStatus();
        const auto* saved =
            pres::saveState(deps.facade.hasUnsavedChanges(), deps.facade.saveFailing()).text;
        if (saved != shownSave) {
            shownSave = saved;
            view.resized();  // the subtitle's width changes
        }
    }

    // Under the title: "SAVED · PAGE 1 PERFORM" (UX-NOTE-09).
    juce::String subtitle() const {
        const auto save =
            pres::saveState(deps.facade.hasUnsavedChanges(), deps.facade.saveFailing());
        auto text = juce::String::fromUTF8(save.text).toUpperCase();
        const auto pages = canvasModel.pages();
        for (std::size_t k = 0; k < pages.size(); ++k) {
            if (pages[k].active) {
                text += juce::String::fromUTF8(" \xC2\xB7 PAGE ") + juce::String(k + 1) + " " +
                        juce::String::fromUTF8(pages[k].name.c_str()).toUpperCase();
            }
        }
        return text;
    }

    // The strip's connection status: dot, port text, activity marks.
    void updateStatus() {
        const auto& f = deps.facade;
        lamps.update(f.outputActivity(), f.inputActivity(),
                     juce::Time::getMillisecondCounterHiRes(),
                     static_cast<double>(deps.theme.number("motion.duration.activity")));
        const int before = connections.bestWidth();
        connections.set(pres::linkColourToken(pres::linkState(f.inputStatus(), f.outputStatus())),
                        juce::String::fromUTF8(
                            pres::shortPortText(f.selectedInput(), f.selectedOutput()).c_str()),
                        lamps.out(), lamps.in());
        if (connections.bestWidth() != before) {
            view.resized();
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
        if (!deps.hosted && !connections.isVisible()) {
            m.addItem("Connections", [this] { showConnections(deps.facade, deps.theme, more); });
        }
        if (m.getNumItems() > 0) {
            m.addSeparator();
        }
        m.addItem("Monitor", [this] { showMonitor(deps, more); });
        m.addItem("Settings", [this] { showSettings(deps, more); });
        if (!deps.hosted) {  // document pickers in an appex are untested
            m.addItem(juce::String::fromUTF8("Export\xE2\x80\xA6"), [this] { exportProject(); });
        }
        m.setLookAndFeel(&more.getLookAndFeel());
        m.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(&more));
    }

    void exportProject() {  // UX-LIB-14 from Edit Mode: the saved current document
        if (deps.hosted) {  // document pickers in an appex are untested
            return;
        }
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

    // ponytail: the stored image is capped at 2048 px on the long side and re-encoded at JPEG
    // quality 0.85 (PNG with alpha stays PNG), about 0.3-1 MB per page; raise only if photos look
    // soft on a 12.9" iPad, and move large images out of the project file if size matters.
    static constexpr int kBackgroundLongSide = 2048;
    static constexpr float kBackgroundJpegQuality = 0.85F;

    void chooseBackgroundImage() {
        chooser =
            std::make_unique<juce::FileChooser>(juce::String::fromUTF8("Choose image\xE2\x80\xA6"),
                                                juce::File(), "*.jpg;*.jpeg;*.png;*.heic");
        chooser->launchAsync(
            juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc) {
                const auto url = fc.getURLResult();
                if (url.isEmpty()) {
                    return;
                }
                const auto encoded = encodeBackground(url);
                const auto r = encoded.isEmpty()
                                   ? foundation::Result<void>{foundation::Error{
                                         foundation::ErrorCategory::validation,
                                         "E_IMAGE",
                                         "The image can't be read",
                                         "",
                                         {}}}
                                   : inspector.set("page.background.image", encoded.toStdString());
                lastError = r.ok() ? std::string{} : r.error().message;
                triggerAsyncUpdate();
            });
    }

    // Decoded, downscaled and re-encoded as base64; empty when JUCE cannot decode the file.
    [[nodiscard]] juce::String encodeBackground(const juce::URL& url) const {
        auto in = url.createInputStream(
            juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress));
        if (!in) {
            return {};
        }
        juce::MemoryBlock bytes;
        in->readIntoMemoryBlock(bytes);
        auto image = juce::ImageFileFormat::loadFrom(bytes.getData(), bytes.getSize());
        if (!image.isValid()) {
            return {};
        }
        const int longSide = std::max(image.getWidth(), image.getHeight());
        if (longSide > kBackgroundLongSide) {
            const float k = static_cast<float>(kBackgroundLongSide) / static_cast<float>(longSide);
            image = image.rescaled(
                std::max(1, juce::roundToInt(static_cast<float>(image.getWidth()) * k)),
                std::max(1, juce::roundToInt(static_cast<float>(image.getHeight()) * k)),
                juce::Graphics::highResamplingQuality);
        }
        juce::MemoryOutputStream out;
        if (image.hasAlphaChannel()) {
            juce::PNGImageFormat().writeImageToStream(image, out);
        } else {
            juce::JPEGImageFormat jpeg;
            jpeg.setQuality(kBackgroundJpegQuality);
            jpeg.writeImageToStream(image, out);
        }
        return juce::Base64::toBase64(out.getData(), out.getDataSize());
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
        m.setLookAndFeel(&view.getLookAndFeel());  // the plug-in's look, not the process default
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
        if (const auto sub = subtitle(); sub != shownSubtitle) {
            shownSubtitle = sub;
            view.resized();  // the title area fits the page's name
        }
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
        if (!deps.hosted) {
            h.connections = [this](juce::Component& anchor) {
                showConnections(deps.facade, deps.theme, anchor);
            };
        }
        h.error = [this](const std::string& e) { lastError = e; };
        h.changed = [this] { triggerAsyncUpdate(); };
        if (!deps.hosted) {
            h.chooseImage = [this] { chooseBackgroundImage(); };
        }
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
        std::string subtitle;  // "KNOB · ID macro-3"
        if (sel) {
            if (const auto path = model::findControl(deps.facade.project(), *sel)) {
                if (const auto* c = model::controlAt(deps.facade.project(), *path)) {
                    const auto* type = deps.types.find(c->type);
                    subtitle = juce::String::fromUTF8(
                                   (type != nullptr ? type->displayName : c->type).c_str())
                                   .toUpperCase()
                                   .toStdString() +
                               " \xC2\xB7 ID " + sel->value();
                }
            }
        }
        auto* panel =
            new RightPanel(deps.theme, std::move(h),
                           {now.title, subtitle, now.fields, now.rows, now.sources, now.error,
                            sel.has_value(), now.learn},
                           px(deps.theme, "component.chrome.inspectorWidth") -
                               (2 * px(deps.theme, "space.3")) - viewport.getScrollBarThickness());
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
                if (shift && !deps.hosted) {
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
    juce::TextButton library{juce::String::fromUTF8("\xE2\x80\xB9  PROJECTS")}, undo{"UNDO"},
        redo{"REDO"}, select{"SELECT"}, grid{"SNAP"}, paletteToggle{"CONTROLS"},
        inspectorToggle{"INSPECTOR"}, more{juce::String::fromUTF8("\xC2\xB7\xC2\xB7\xC2\xB7")},
        play{"PLAY"}, dupAction{"DUPLICATE"}, learnAction{"LEARN"}, deleteAction{"DELETE"};
    LinkStatusButton connections{deps.theme};
    ActivityLamps lamps;
    ButtonGroup group{deps.theme, nullptr, "color.border.default", false};
    ButtonGroup selectionBar{deps.theme, "color.surface.overlay", "color.border.strong", false};
    SidePanel palettePanel{deps.theme, true};
    SidePanel inspectorPanel{deps.theme, false};
    juce::Rectangle<int> titleArea;
    const char* shownSave = nullptr;
    juce::String shownSubtitle;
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

EditorView::EditorView(UiDeps deps) {
    // Assigned in the body, not the init list: Impl's constructor calls resized(), which must
    // find impl_ already constructed (null), not uninitialised.
    impl_ = std::make_unique<Impl>(*this, deps);
    setWantsKeyboardFocus(true);
}

EditorView::~EditorView() = default;

void EditorView::paint(juce::Graphics& g) {
    if (!impl_) {
        return;
    }
    const auto& t = impl_->deps.theme;
    g.fillAll(col(t, "color.surface.sunken"));
    const auto frame = screenFrameOf(*this, t, impl_->deps.hosted);
    paintStrip(g, t, getWidth(), juce::roundToInt(frame.strip.bottom()));
    // Title, then the autosave state (UX-NOTE-09) and the page: "SAVED · PAGE 1 PERFORM".
    auto r = impl_->titleArea;
    if (r.isEmpty() || impl_->deps.facade.mode() == application::Mode::library) {
        return;
    }
    const auto save =
        pres::saveState(impl_->deps.facade.hasUnsavedChanges(), impl_->deps.facade.saveFailing());
    g.setColour(col(t, "color.text.primary"));
    g.setFont(toFont({t.number("type.size.lg"), presentation::FontWeight::semibold}));
    g.drawText(juce::String::fromUTF8(impl_->deps.facade.project().meta.name.c_str()),
               r.removeFromTop(r.getHeight() / 2 + px(t, "space.1")),
               juce::Justification::bottomLeft, true);
    const auto mono = valueFont(t, "type.size.2xs");
    g.setFont(mono);
    const auto state = juce::String::fromUTF8(save.text).toUpperCase();
    const int sw = std::min(r.getWidth(), textWidth(mono, state));
    g.setColour(col(t, save.colourToken));
    g.drawText(state, r.removeFromLeft(sw), juce::Justification::topLeft, true);
    g.setColour(col(t, "color.text.tertiary"));
    g.drawText(impl_->subtitle().substring(state.length()), r, juce::Justification::topLeft, true);
}

// Top strip (UI_UX_SPEC §4.1, §4.3): Projects, title, the centred group, connection status, "…",
// Play; items that do not fit go into "…". Palette and inspector as full-height side panels, the
// canvas between them, the numbered page tabs under it.
void EditorView::resized() {
    if (!impl_) {
        return;  // Impl's constructor runs a first update before impl_ is set
    }
    auto& i = *impl_;
    const auto& t = i.deps.theme;
    const auto frame = screenFrameOf(*this, t, impl_->deps.hosted);
    // Narrow windows (iPad portrait) start with the side panels hidden until toggled.
    if (!i.userToggled && getWidth() > 0) {
        const bool wide = getWidth() >= (2 * (px(t, "component.chrome.paletteWidth") +
                                              px(t, "component.chrome.inspectorWidth"))) -
                                            px(t, "component.chrome.paletteWidth");
        i.showPalette = i.showInspector = wide;
        i.paletteToggle.setToggleState(wide, juce::dontSendNotification);
        i.inspectorToggle.setToggleState(wide, juce::dontSendNotification);
    }

    const int h = px(t, "component.chrome.stripControlHeight");
    const int gap = px(t, "space.2");
    auto bar = toJuce(frame.strip);
    bar = bar.withSizeKeepingCentre(bar.getWidth(), h);
    // A strip button: its caps legend plus space.3 a side (JUCE's best width pads by the height).
    const auto best = [&t](juce::TextButton& b, int height) {
        // The drawn play triangle (ms.playIcon) and its gap need room the text width omits.
        const int icon = b.getProperties().contains("ms.playIcon") ? px(t, "space.4") : 0;
        return std::max(height, b.getBestWidthForHeight(height) - height + px(t, "space.6") + icon);
    };
    const bool open = i.deps.facade.mode() != application::Mode::library;
    const int title = std::clamp(
        std::max(textWidth(
                     toFont({t.number("type.size.lg"), pres::FontWeight::semibold}),
                     juce::String::fromUTF8(open ? i.deps.facade.project().meta.name.c_str() : "")),
                 textWidth(valueFont(t, "type.size.2xs"), open ? i.subtitle() : juce::String())),
        px(t, "component.chrome.tabMinWidth"), px(t, "component.chrome.paletteWidth"));
    // Items left to right with their UI_UX_SPEC §4.3 overflow priority.
    std::vector<juce::Component*> items{
        &i.library,         nullptr, &i.undo,        &i.redo, &i.select, &i.paletteToggle,
        &i.inspectorToggle, &i.grid, &i.connections, &i.play};
    const std::vector<int> priorities{1, 1, 2, 2, 3, 2, 2, 4, 3, 1};
    std::vector<float> widths;
    for (auto* c : items) {
        int w = title;
        if (c == &i.connections) {
            w = i.deps.hosted ? 0 : i.connections.bestWidth();
        } else if (auto* b = dynamic_cast<juce::TextButton*>(c); b != nullptr) {
            w = best(*b, h);
        }
        widths.push_back(static_cast<float>(w));
    }
    const auto shown = pres::toolbarFit(widths, priorities, static_cast<float>(bar.getWidth()),
                                        static_cast<float>(gap), static_cast<float>(h + gap));
    for (std::size_t k = 0; k < items.size(); ++k) {
        if (items[k] != nullptr) {
            items[k]->setVisible(shown[k] && !(i.deps.hosted && items[k] == &i.connections));
        }
    }
    const auto width = [&](juce::Component& b) {
        const auto k =
            static_cast<std::size_t>(std::find(items.begin(), items.end(), &b) - items.begin());
        return static_cast<int>(widths[k]);
    };

    i.library.setBounds(bar.removeFromLeft(width(i.library)));
    bar.removeFromLeft(gap + px(t, "space.2"));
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

    auto area = getLocalBounds().withTop(juce::roundToInt(frame.strip.bottom()));
    i.palettePanel.setVisible(i.showPalette);
    if (i.showPalette) {
        i.palettePanel.setBounds(area.removeFromLeft(px(t, "component.chrome.paletteWidth")));
        const auto c = i.palettePanel.contentArea();
        i.paletteViewport.setBounds(c);
        if (i.palette.layoutFor(c.getWidth()) > c.getHeight()) {
            i.palette.layoutFor(c.getWidth() - i.paletteViewport.getScrollBarThickness());
        }
    }
    i.inspectorPanel.setVisible(i.showInspector);
    if (i.showInspector) {
        i.inspectorPanel.setBounds(area.removeFromRight(px(t, "component.chrome.inspectorWidth")));
        i.viewport.setBounds(i.inspectorPanel.contentArea());
    }
    const auto bottom = toJuce(frame.bottomBar);
    area = area.withBottom(bottom.getY())
               .reduced(px(t, "space.4"), 0)
               .withTrimmedTop(px(t, "space.4"));
    i.canvas.setBounds(area);
    const auto column = bottom.withX(area.getX()).withWidth(area.getWidth());
    i.tabs.setBounds(column.withSizeKeepingCentre(
        std::min(column.getWidth(), i.tabs.preferredWidth()), column.getHeight()));
    i.updateSelectionBar();
    repaint();
}

bool EditorView::keyPressed(const juce::KeyPress& key) { return impl_->keyPressed(key); }

}  // namespace ms::ui_juce
