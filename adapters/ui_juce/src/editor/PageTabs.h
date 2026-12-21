#pragma once

#include "EditorStyle.h"

#include "ms/foundation/Result.h"
#include "ms/presentation/editor/EditorCanvasModel.h"

#include <algorithm>
#include <functional>
#include <memory>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

namespace ms::ui_juce {

// Page tabs of Edit Mode in the bottom-centre capsule (DESIGN_SYSTEM §12.5, UX-PAGE-01..06):
// the active tab is a filled pill, "+" adds a page. Thread: main.
class PageTabs final : public juce::Component, private juce::Timer {
public:
    struct Hooks {
        std::function<std::vector<presentation::PageTab>()> pages;
        std::function<void(std::size_t)> select;
        std::function<void()> add;
        std::function<foundation::Result<void>(std::size_t, std::string)> rename;
        std::function<foundation::Result<void>(std::size_t, std::size_t)> move;
        std::function<foundation::Result<void>(std::size_t)> remove;
    };

    PageTabs(const design::ResolvedTheme& theme, Hooks hooks)
        : theme_(theme), hooks_(std::move(hooks)) {}

    // Re-reads the pages; keeps the active tab in view (UX-PAGE-06).
    void refresh() {
        tabs_ = hooks_.pages();
        layout();
        for (std::size_t i = 0; i < tabs_.size(); ++i) {
            if (tabs_[i].active && i != lastActive_) {
                lastActive_ = i;
                const auto r = rects_[i];
                const auto room = getWidth() - addWidth() - pad();
                if (r.getRight() - scrollX_ > room) {
                    scrollX_ = r.getRight() - room;
                }
                if (r.getX() - scrollX_ < 0) {
                    scrollX_ = r.getX();
                }
            }
        }
        repaint();
    }

    void resized() override { layout(); }

    // The capsule width that shows every tab and the add button.
    [[nodiscard]] int preferredWidth() const { return totalWidth() + addWidth() + (2 * pad()); }

    void paint(juce::Graphics& g) override {
        using namespace estyle;
        const auto capsule = getLocalBounds().toFloat().reduced(0.5F);
        g.setColour(col(theme_, "color.surface.chrome"));
        g.fillRoundedRectangle(capsule, capsule.getHeight() / 2);
        g.setColour(col(theme_, "color.border.default"));
        g.drawRoundedRectangle(capsule, capsule.getHeight() / 2, num(theme_, "stroke.hairline"));
        g.saveState();
        g.reduceClipRegion(pad(), 0, getWidth() - addWidth() - (2 * pad()), getHeight());
        const auto order = displayOrder();
        for (const auto i : order) {
            auto r = rects_[i].translated(-scrollX_, 0);
            const bool dragged = dragging_ && std::cmp_equal(i, dragFrom_);
            if (dragged) {
                r = r.withX(dragX_ - dragOffset_);
            } else if (dragging_) {
                r = shifted(i, r);
            }
            if (std::cmp_equal(renaming_, i)) {
                continue;
            }
            if (tabs_[i].active || dragged) {
                g.setColour(col(theme_, dragged ? "color.surface.pressed" : "color.accent.dim"));
                g.fillRoundedRectangle(r.toFloat(), static_cast<float>(r.getHeight()) / 2);
            }
            g.setColour(
                col(theme_, tabs_[i].active ? "color.text.primary" : "color.text.secondary"));
            g.setFont(font(theme_, "type.size.sm", tabs_[i].active));
            g.drawText(tabs_[i].name, r.reduced(px(theme_, "space.3"), 0),
                       juce::Justification::centred, true);
        }
        g.restoreState();
        const auto add = addRect();
        g.setColour(col(theme_, "color.accent.default"));
        g.setFont(font(theme_, "type.size.xl"));
        g.drawText("+", add, juce::Justification::centred);
    }

    void mouseDown(const juce::MouseEvent& e) override {
        stopTimer();
        longPressed_ = false;
        dragFrom_ = -1;
        dragging_ = false;
        if (addRect().contains(e.getPosition())) {
            hooks_.add();
            return;
        }
        const auto i = tabAt(e.getPosition());
        if (i < 0) {
            return;
        }
        if (e.mods.isPopupMenu()) {
            showMenu(static_cast<std::size_t>(i));
            return;
        }
        hooks_.select(static_cast<std::size_t>(i));
        dragFrom_ = i;
        dragOffset_ = e.x - (rects_[static_cast<std::size_t>(i)].getX() - scrollX_);
        if (e.source.isTouch()) {
            startTimer(px("motion.duration.longPress"));
        }
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (dragFrom_ < 0) {
            return;
        }
        if (!dragging_) {
            if (e.getDistanceFromDragStart() <= kPointerSlop) {
                return;
            }
            if (e.source.isTouch() && !longPressed_) {
                stopTimer();
                return;
            }
            dragging_ = true;
            stopTimer();
        }
        dragX_ = e.x;
        const auto cx = e.x + scrollX_ - dragOffset_ +
                        (rects_[static_cast<std::size_t>(dragFrom_)].getWidth() / 2);
        int to = 0;
        for (std::size_t i = 0; i < rects_.size(); ++i) {
            if (std::cmp_not_equal(i, dragFrom_) && rects_[i].getCentreX() < cx) {
                ++to;
            }
        }
        dropIndex_ = to;
        repaint();
    }

    void mouseUp(const juce::MouseEvent& e) override {
        stopTimer();
        if (dragging_ && dropIndex_ != dragFrom_ && dragFrom_ >= 0) {
            static_cast<void>(hooks_.move(static_cast<std::size_t>(dragFrom_),
                                          static_cast<std::size_t>(dropIndex_)));
        } else if (!dragging_ && longPressed_ && dragFrom_ >= 0) {
            showMenu(static_cast<std::size_t>(dragFrom_));
        }
        static_cast<void>(e);
        dragging_ = false;
        dragFrom_ = -1;
        longPressed_ = false;
        repaint();
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override {
        if (const auto i = tabAt(e.getPosition()); i >= 0) {
            beginRename(static_cast<std::size_t>(i));
        }
    }

    void mouseWheelMove(const juce::MouseEvent& /*event*/,
                        const juce::MouseWheelDetails& w) override {
        const auto max = std::max(0, totalWidth() - (getWidth() - addWidth() - (2 * pad())));
        scrollX_ =
            std::clamp(scrollX_ - juce::roundToInt((w.deltaX != 0 ? w.deltaX : w.deltaY) *
                                                   theme_.number("component.chrome.tabWheelScale")),
                       0, max);
        repaint();
    }

    void beginRename(std::size_t i) {
        if (i >= tabs_.size()) {
            return;
        }
        renaming_ = static_cast<int>(i);
        editor_ = std::make_unique<juce::TextEditor>();
        estyle::styleEditor(*editor_, theme_);
        editor_->setText(tabs_[i].name, false);
        editor_->setBounds(
            rects_[i].translated(-scrollX_, 0).reduced(px("space.1"), px("space.1")));
        editor_->setInputRestrictions(64);
        editor_->onReturnKey = [this] { endRename(true); };
        editor_->onEscapeKey = [this] { endRename(false); };
        editor_->onFocusLost = [this] { endRename(true); };
        addAndMakeVisible(*editor_);
        editor_->grabKeyboardFocus();
        editor_->selectAll();
        repaint();
    }

private:
    static constexpr int kPointerSlop = 4;  // UX-PAGE-04

    int px(const char* token) const { return estyle::px(theme_, token); }
    int px(const design::ResolvedTheme& /*unused*/, const char* token) const { return px(token); }
    int pad() const { return px("space.1"); }
    int addWidth() const { return getHeight() - (2 * pad()); }
    juce::Rectangle<int> addRect() const {
        return {getWidth() - pad() - addWidth(), pad(), addWidth(), getHeight() - (2 * pad())};
    }
    int totalWidth() const { return rects_.empty() ? 0 : rects_.back().getRight() - pad(); }

    void layout() {
        rects_.clear();
        int x = pad();
        const auto font = estyle::font(theme_, "type.size.sm", true);
        for (const auto& t : tabs_) {
            const auto w =
                std::max(px("component.chrome.tabMinWidth"),
                         juce::roundToInt(juce::GlyphArrangement::getStringWidth(font, t.name)) +
                             (2 * px("space.3")));
            rects_.emplace_back(x, pad(), w, getHeight() - (2 * pad()));
            x += w;
        }
        scrollX_ = std::clamp(scrollX_, 0,
                              std::max(0, x - pad() - (getWidth() - addWidth() - (2 * pad()))));
    }

    int tabAt(juce::Point<int> p) const {
        if (p.x >= getWidth() - addWidth() - pad()) {
            return -1;
        }
        for (std::size_t i = 0; i < rects_.size(); ++i) {
            if (rects_[i].translated(-scrollX_, 0).contains(p)) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    // Tab indices in the order they are drawn (live reorder while dragging).
    std::vector<std::size_t> displayOrder() const {
        std::vector<std::size_t> order(tabs_.size());
        std::iota(order.begin(), order.end(), std::size_t{0});
        return order;
    }

    // Other tabs shift live while one is dragged: slide the neighbours between from and drop.
    juce::Rectangle<int> shifted(std::size_t i, juce::Rectangle<int> r) const {
        const auto from = static_cast<std::size_t>(dragFrom_);
        const auto to = static_cast<std::size_t>(dropIndex_);
        const auto w = rects_[from].getWidth();
        if (from < to && i > from && i <= to) {
            return r.translated(-w, 0);
        }
        if (from > to && i >= to && i < from) {
            return r.translated(w, 0);
        }
        return r;
    }

    void timerCallback() override {
        stopTimer();
        longPressed_ = true;  // a drag may follow; release without one opens the menu
    }

    void showMenu(std::size_t i) {
        juce::PopupMenu m;
        m.addItem(1, "Rename");
        m.addItem(2, "Delete page", tabs_.size() > 1);
        m.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(this),
                        [sp = juce::Component::SafePointer<PageTabs>(this), i](int r) {
                            if (sp == nullptr) {
                                return;
                            }
                            if (r == 1) {
                                sp->beginRename(i);
                            } else if (r == 2) {
                                static_cast<void>(sp->hooks_.remove(i));
                            }
                        });
    }

    void endRename(bool commit) {
        if (renaming_ < 0 || !editor_) {
            return;
        }
        const auto i = static_cast<std::size_t>(renaming_);
        const auto name = editor_->getText().trim().toStdString();
        renaming_ = -1;
        editor_->setVisible(false);
        // Deleted after this callback has returned.
        juce::MessageManager::callAsync(
            [e = std::shared_ptr<juce::TextEditor>(std::move(editor_))] {});
        if (commit && !name.empty()) {
            static_cast<void>(hooks_.rename(i, name));  // a rejected name leaves the old one
        }
        repaint();
    }

    const design::ResolvedTheme& theme_;
    Hooks hooks_;
    std::vector<presentation::PageTab> tabs_;
    std::vector<juce::Rectangle<int>> rects_;
    std::unique_ptr<juce::TextEditor> editor_;
    int renaming_ = -1;
    int scrollX_ = 0;
    std::size_t lastActive_ = static_cast<std::size_t>(-1);
    int dragFrom_ = -1, dropIndex_ = 0, dragX_ = 0, dragOffset_ = 0;
    bool dragging_ = false, longPressed_ = false;
};

}  // namespace ms::ui_juce
