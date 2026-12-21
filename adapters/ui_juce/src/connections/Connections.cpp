#include "ms/ui_juce/connections/Connections.h"

#include "ms/ui_juce/render/Render.h"

#include <string>
#include <vector>

namespace ms::ui_juce {
namespace {

const char* statusText(routing::PortStatus s) {
    switch (s) {
    case routing::PortStatus::connected:
        return "connected";
    case routing::PortStatus::missing:
        return "missing";
    case routing::PortStatus::unmapped:
        break;
    }
    return "not selected";
}

// Input and output pickers; combo id 1 = "None", id n + 2 = endpoint n of the matching direction.
class ConnectionsView final : public juce::Component {
public:
    ConnectionsView(application::AppFacade& facade, const design::ResolvedTheme& theme)
        : facade_(facade), theme_(theme) {
        setSize(380, 130);
        for (auto* l : {&inLabel_, &outLabel_}) {
            l->setColour(juce::Label::textColourId,
                         toColour(theme_.colour("color.text.secondary")));
            addAndMakeVisible(*l);
        }
        inLabel_.setText("Input", juce::dontSendNotification);
        outLabel_.setText("Output", juce::dontSendNotification);
        for (auto* s : {&inStatus_, &outStatus_}) {
            s->setColour(juce::Label::textColourId,
                         toColour(theme_.colour("color.text.secondary")));
            addAndMakeVisible(*s);
        }
        addAndMakeVisible(inBox_);
        addAndMakeVisible(outBox_);
        inBox_.onChange = [this] { choose(true); };
        outBox_.onChange = [this] { choose(false); };
        refresh();
        conn_ = facade_.changed.connect([this] { refresh(); });
    }

    void resized() override {
        auto r = getLocalBounds().reduced(12);
        auto row = [&r](juce::Label& l, juce::ComboBox& b, juce::Label& s) {
            auto line = r.removeFromTop(28);
            l.setBounds(line.removeFromLeft(60));
            b.setBounds(line);
            s.setBounds(r.removeFromTop(22).withTrimmedLeft(60));
            r.removeFromTop(6);
        };
        row(inLabel_, inBox_, inStatus_);
        row(outLabel_, outBox_, outStatus_);
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(toColour(theme_.colour("color.surface.chrome")));
    }

private:
    void fill(juce::ComboBox& box, std::vector<routing::EndpointRef>& refs, routing::Direction dir,
              const std::optional<routing::EndpointRef>& selected) {
        refs.clear();
        box.clear(juce::dontSendNotification);
        box.addItem("None", 1);
        int pick = 1;
        for (const auto& e : facade_.endpoints()) {
            if (e.direction != dir) {
                continue;
            }
            refs.push_back(e.ref);
            const int id = static_cast<int>(refs.size()) + 1;
            box.addItem(e.ref.name, id);
            if (selected && selected->identifier == e.ref.identifier) {
                pick = id;
            }
        }
        // A selected endpoint that is no longer listed keeps its name visible.
        if (selected && pick == 1) {
            refs.push_back(*selected);
            pick = static_cast<int>(refs.size()) + 1;
            box.addItem(selected->name + " (missing)", pick);
        }
        box.setSelectedId(pick, juce::dontSendNotification);
    }

    void refresh() {
        fill(inBox_, inRefs_, routing::Direction::input, facade_.selectedInput());
        fill(outBox_, outRefs_, routing::Direction::output, facade_.selectedOutput());
        inStatus_.setText(statusText(facade_.inputStatus()), juce::dontSendNotification);
        outStatus_.setText(statusText(facade_.outputStatus()), juce::dontSendNotification);
    }

    void choose(bool input) {
        auto& box = input ? inBox_ : outBox_;
        const auto& refs = input ? inRefs_ : outRefs_;
        std::optional<routing::EndpointRef> e;
        if (const auto id = box.getSelectedId(); id >= 2) {
            e = refs[static_cast<std::size_t>(id - 2)];
        }
        const auto result = input ? facade_.selectInput(e) : facade_.selectOutput(e);
        if (!result.ok()) {
            (input ? inStatus_ : outStatus_)
                .setText(result.error().message, juce::dontSendNotification);
        }
    }

    application::AppFacade& facade_;
    const design::ResolvedTheme& theme_;
    juce::Label inLabel_, outLabel_, inStatus_, outStatus_;
    juce::ComboBox inBox_, outBox_;
    std::vector<routing::EndpointRef> inRefs_, outRefs_;
    foundation::Connection conn_;
};

}  // namespace

void showConnections(application::AppFacade& facade, const design::ResolvedTheme& theme,
                     juce::Component& anchor) {
    juce::CallOutBox::launchAsynchronously(std::make_unique<ConnectionsView>(facade, theme),
                                           anchor.getScreenBounds(), nullptr);
}

}  // namespace ms::ui_juce
