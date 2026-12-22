#pragma once

#include "ms/presentation/performance/ArpPanelModel.h"
#include "ms/ui_juce/UiDeps.h"
#include "ms/ui_juce/chrome/Chrome.h"
#include "ms/ui_juce/render/Render.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <utility>

namespace ms::ui_juce {

// The arpeggiator panel of a keyboard in Play mode (UI_UX_SPEC.md §7.8): a child of the
// PerformanceView over the surface, non-modal so fingers already down keep playing. Rows of
// buttons from ArpPanelModel, the lit one the current value. Thread: main.
class ArpPanel final : public juce::Component {
public:
    ArpPanel(const UiDeps& deps, presentation::ArpPanelModel model)
        : theme_(deps.theme), model_(std::move(model)), project_(deps.facade.project().id),
          facade_(deps.facade) {}

    // The keyboard or its project is gone (a state restore can replace the project in place).
    [[nodiscard]] bool stale() const {
        return facade_.project().id != project_ || !model_.exists();
    }
    [[nodiscard]] const model::ControlId& control() const { return model_.control(); }

    // Button width and the title column are the chrome row height (a 44 pt touch target).
    [[nodiscard]] float width() const {
        return static_cast<float>((2 * px("space.3")) + titleWidth() + (6 * cell()));
    }
    [[nodiscard]] float height(bool compact) const {
        return static_cast<float>((2 * pad(compact)) + (4 * cell()) + (3 * gap(compact)));
    }
    void setCompact(bool compact) { compact_ = compact; }

    void paint(juce::Graphics& g) override {
        const float radius = theme_.number("radius.md");
        const auto body = getLocalBounds().toFloat().reduced(0.5F);
        g.setColour(toColour(theme_.colour("color.surface.chrome")));
        g.fillRoundedRectangle(body, radius);
        g.setColour(toColour(theme_.colour("color.border.control")));
        g.drawRoundedRectangle(body, radius, theme_.number("stroke.hairline"));
        const auto rows = model_.rows();
        for (std::size_t i = 0; i < rows.size(); ++i) {
            g.setFont(legendFont(theme_, "type.size.sm"));
            g.setColour(toColour(theme_.colour("color.text.secondary")));
            g.drawText(rows[i].title, titleRect(i), juce::Justification::centredLeft, false);
            for (std::size_t o = 0; o < rows[i].options.size(); ++o) {
                button(g, optionRect(i, o, rows[i].options.size()), rows[i].options[o].label,
                       rows[i].options[o].active, true);
            }
        }
        g.setFont(legendFont(theme_, "type.size.sm"));
        g.setColour(toColour(theme_.colour("color.text.secondary")));
        g.drawText("GATE", titleRect(3), juce::Justification::centredLeft, false);
        button(g, gateRect(0), juce::String::fromUTF8("\xE2\x88\x92"), false,
               model_.canStepGate(-1));
        button(g, gateRect(2), "+", false, model_.canStepGate(1));
        g.setFont(valueFont(theme_, "type.size.md", true));
        g.setColour(toColour(theme_.colour("color.text.primary")));
        g.drawText(model_.gateText(), gateRect(1), juce::Justification::centred, false);
    }

    void mouseDown(const juce::MouseEvent& e) override {
        const auto p = e.getPosition();
        const auto rows = model_.rows();
        for (std::size_t i = 0; i < rows.size(); ++i) {
            for (std::size_t o = 0; o < rows[i].options.size(); ++o) {
                if (optionRect(i, o, rows[i].options.size()).contains(p)) {
                    model_.choose(i, o);
                }
            }
        }
        if (gateRect(0).contains(p)) {
            model_.stepGate(-1);
        } else if (gateRect(2).contains(p)) {
            model_.stepGate(1);
        }
        repaint();
    }

private:
    [[nodiscard]] int px(const char* token) const { return juce::roundToInt(theme_.number(token)); }
    [[nodiscard]] int cell() const { return px("component.chrome.rowHeight"); }
    [[nodiscard]] int titleWidth() const { return cell() + px("space.2"); }
    [[nodiscard]] int pad(bool compact) const { return px(compact ? "space.2" : "space.3"); }
    [[nodiscard]] int gap(bool compact) const { return px(compact ? "space.1" : "space.2"); }
    [[nodiscard]] juce::Rectangle<int> rowRect(std::size_t row) const {
        const int p = pad(compact_);
        return {px("space.3"), p + (static_cast<int>(row) * (cell() + gap(compact_))),
                getWidth() - (2 * px("space.3")), cell()};
    }
    [[nodiscard]] juce::Rectangle<int> titleRect(std::size_t row) const {
        return rowRect(row).withWidth(titleWidth());
    }
    [[nodiscard]] juce::Rectangle<int> optionRect(std::size_t row, std::size_t option,
                                                  std::size_t count) const {
        const auto r = rowRect(row).withTrimmedLeft(titleWidth());
        const int w = r.getWidth() / static_cast<int>(count);
        return {r.getX() + (static_cast<int>(option) * w), r.getY(), w, r.getHeight()};
    }
    // 0 = −, 1 = the value, 2 = +.
    [[nodiscard]] juce::Rectangle<int> gateRect(int part) const {
        const auto r = rowRect(3).withTrimmedLeft(titleWidth());
        const int w = r.getWidth() / 3;
        return {r.getX() + (part * w), r.getY(), w, r.getHeight()};
    }

    void button(juce::Graphics& g, juce::Rectangle<int> r, const juce::String& text, bool lit,
                bool enabled) const {
        const auto body = r.toFloat().reduced(theme_.number("space.half"));
        g.setColour(toColour(theme_.colour(lit ? "color.accent.default" : "color.surface.raised")));
        g.fillRoundedRectangle(body, theme_.number("radius.sm"));
        g.setColour(toColour(theme_.colour("color.border.control")));
        g.drawRoundedRectangle(body, theme_.number("radius.sm"), theme_.number("stroke.hairline"));
        g.setFont(legendFont(theme_, "type.size.sm"));
        g.setColour(toColour(theme_.colour(lit       ? "color.text.onColor"
                                           : enabled ? "color.text.primary"
                                                     : "color.text.disabled")));
        g.drawText(text, r, juce::Justification::centred, false);
    }

    const design::ResolvedTheme& theme_;
    presentation::ArpPanelModel model_;
    model::ProjectId project_;
    application::AppFacade& facade_;
    bool compact_ = false;
};

}  // namespace ms::ui_juce
