#include "ms/ui_juce/monitor/Monitor.h"

#include "monitor/Panel.h"

#include "ms/presentation/monitor/MonitorModel.h"
#include "ms/ui_juce/render/Render.h"

#include <array>

namespace ms::ui_juce {
namespace {

using presentation::MonitorModel;

// MIDI monitor panel (UI_UX_SPEC §9.2, UX-MON-01, -03, -04): direction filter, Pause, Clear and
// the rows of a MonitorModel, appended once per frame. While scrolled to the bottom the list
// follows new rows; scrolled up, it stays and offers "Jump to latest".
class MonitorView final : public juce::Component, private juce::ListBoxModel {
public:
    explicit MonitorView(const UiDeps& deps)
        : theme_(deps.theme), hosted_(deps.hosted), model_(deps.facade, deps.clock) {
        const auto text = toColour(theme_.colour("color.text.primary"));
        for (auto* b : {&both_, &in_, &out_}) {
            b->setClickingTogglesState(true);
            b->setRadioGroupId(1);
            addAndMakeVisible(*b);
        }
        both_.setToggleState(true, juce::dontSendNotification);
        both_.onClick = [this] { filter(MonitorModel::Filter::both); };
        in_.onClick = [this] { filter(MonitorModel::Filter::in); };
        out_.onClick = [this] { filter(MonitorModel::Filter::out); };
        pause_.onClick = [this] {
            model_.setPaused(!model_.paused());
            pause_.setButtonText(model_.paused() ? "Resume" : "Pause");
            refresh();
        };
        clear_.onClick = [this] {
            model_.clear();
            newRows_ = 0;
            following_ = true;
            refresh();
        };
        jump_.onClick = [this] {
            following_ = true;
            newRows_ = 0;
            refresh();
        };
        addAndMakeVisible(pause_);
        addAndMakeVisible(clear_);
        addChildComponent(jump_);
        list_.setModel(this);
        list_.setRowHeight(
            juce::roundToInt(theme_.number("type.size.sm") + (2 * theme_.number("space.1"))));
        list_.setColour(juce::ListBox::backgroundColourId,
                        toColour(theme_.colour("color.surface.sunken")));
        list_.setColour(juce::ListBox::textColourId, text);
        addAndMakeVisible(list_);
        static_cast<void>(model_.onFrame());
        list_.updateContent();
    }

    ~MonitorView() override { list_.setModel(nullptr); }
    MonitorView(const MonitorView&) = delete;
    MonitorView& operator=(const MonitorView&) = delete;
    MonitorView(MonitorView&&) = delete;
    MonitorView& operator=(MonitorView&&) = delete;

    void paint(juce::Graphics& g) override {
        g.fillAll(toColour(theme_.colour("color.surface.chrome")));
    }

    void resized() override {
        const int gap = juce::roundToInt(theme_.number("space.2"));
        const int buttonWidth = juce::roundToInt(theme_.number("component.chrome.tabMinWidth"));
        auto r = getLocalBounds().reduced(gap);
        auto header =
            r.removeFromTop(juce::roundToInt(theme_.number("component.chrome.inputHeight")));
        for (auto* b : {&both_, &in_, &out_}) {
            b->setBounds(header.removeFromLeft(buttonWidth));
        }
        clear_.setBounds(header.removeFromRight(buttonWidth));
        header.removeFromRight(gap);
        pause_.setBounds(header.removeFromRight(buttonWidth));
        r.removeFromTop(gap);
        list_.setBounds(r);
        const int jumpHeight = juce::roundToInt(theme_.number("component.chrome.inputHeight"));
        jump_.setBounds(r.removeFromBottom(jumpHeight + gap)
                            .withTrimmedBottom(gap)
                            .withSizeKeepingCentre(buttonWidth * 3, jumpHeight));
    }

private:
    // juce::ListBoxModel
    int getNumRows() override { return static_cast<int>(model_.rows().size()); }

    void paintListBoxItem(int row, juce::Graphics& g, int width, int height,
                          bool /*rowIsSelected*/) override {
        const auto& rows = model_.rows();
        if (row < 0 || static_cast<std::size_t>(row) >= rows.size()) {
            return;
        }
        const auto& r = rows[static_cast<std::size_t>(row)];
        // Column shares of the width: time, direction, endpoint, control, channel, type, data, hex.
        constexpr std::array<float, 8> shares{0.08F, 0.05F, 0.17F, 0.13F,
                                              0.04F, 0.11F, 0.2F,  0.22F};
        const std::array<const std::string*, 8> cells{
            &r.time, &r.direction, &r.endpoint, &r.control, &r.channel, &r.type, &r.data, &r.hex};
        g.setFont(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(),
                                    theme_.number("type.size.sm"), juce::Font::plain));
        const int pad = juce::roundToInt(theme_.number("space.1"));
        float x = 0;
        for (std::size_t i = 0; i < cells.size(); ++i) {
            const float w = shares[i] * static_cast<float>(width);
            g.setColour(toColour(theme_.colour(
                i == 1 && r.direction == "OUT" ? "color.accent.default" : "color.text.primary")));
            // The host bus is the only endpoint there.
            g.drawText(i == 2 && hosted_ ? juce::String("Host") : juce::String(*cells[i]),
                       juce::roundToInt(x) + pad, 0, juce::roundToInt(w) - pad, height,
                       juce::Justification::centredLeft, true);
            x += w;
        }
    }

    void filter(MonitorModel::Filter f) {
        model_.setFilter(f);
        following_ = true;
        newRows_ = 0;
        refresh();
    }

    // Once per display frame.
    void tick() {
        following_ = following_ ? true : atBottom();
        const auto before = model_.rows().size();
        if (!model_.onFrame()) {
            return;
        }
        const auto after = model_.rows().size();
        if (!following_ && after > before) {
            newRows_ += after - before;
        }
        refresh();
    }

    void refresh() {
        const juce::ScopedValueSetter<bool> updating(updating_, true);
        list_.updateContent();
        list_.repaint();
        if (following_ && getNumRows() > 0) {
            list_.scrollToEnsureRowIsOnscreen(getNumRows() - 1);
        }
        jump_.setVisible(!following_);
        jump_.setButtonText("Paused: " + juce::String(newRows_) +
                            juce::String::fromUTF8(" new \u00b7 Jump to latest"));
    }

    [[nodiscard]] bool atBottom() {
        const auto* vp = list_.getViewport();
        const auto* content = vp->getViewedComponent();
        return content == nullptr ||
               vp->getViewPositionY() + vp->getViewHeight() >= content->getHeight() - 1;
    }

    // Scrolling up by hand stops following; checked on every scroll.
    void listWasScrolled() override {
        if (!updating_ && following_ && !atBottom()) {
            following_ = false;
            newRows_ = 0;
            jump_.setVisible(true);
        }
    }

    const design::ResolvedTheme& theme_;
    bool hosted_;
    MonitorModel model_;
    juce::TextButton both_{"Both"}, in_{"In"}, out_{"Out"}, pause_{"Pause"}, clear_{"Clear"};
    juce::TextButton jump_;
    juce::ListBox list_{"MIDI monitor", nullptr};
    bool following_ = true;
    bool updating_ = false;  // our own scrolling is not the user's
    std::size_t newRows_ = 0;
    juce::VBlankAttachment vblank_{this, [this] { tick(); }};
};

}  // namespace

void showMonitor(const UiDeps& deps, juce::Component& anchor) {
    // ponytail: token missing, the monitor's initial window size (macOS)
    const juce::Rectangle<int> size{0, 0, 900, 520};
    showPanel(anchor, "MIDI Monitor", std::make_unique<MonitorView>(deps), size, deps.theme,
              deps.hosted);
}

}  // namespace ms::ui_juce
