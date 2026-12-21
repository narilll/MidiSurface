#include "ms/ui_juce/connections/Connections.h"

#include "ms/ui_juce/render/Render.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <algorithm>
#include <string>
#include <vector>

namespace ms::ui_juce {
namespace {
// A layout sentinel, not a design size: the panel measures its content, then setSize shrinks it.
constexpr int kUnboundedHeight = 100000;

const char* statusText(routing::PortStatus s) {
    switch (s) {
    case routing::PortStatus::connected:
        return "Connected";
    case routing::PortStatus::missing:
        return "Not connected";
    case routing::PortStatus::unmapped:
        break;
    }
    return "Not set";
}

juce::String text(const std::string& s) { return juce::String::fromUTF8(s.c_str()); }

// UX-CONN-01..-06, -08. Menu item ids: 1 = "None", n + 2 = entry n of the matching list. The
// content is rebuilt asynchronously on every change, never while a menu is open.
class ConnectionsView final : public juce::Component, private juce::AsyncUpdater {
public:
    ConnectionsView(application::AppFacade& facade, const design::ResolvedTheme& theme)
        : facade_(facade), theme_(theme) {
        rebuild();
        conn_ = facade_.changed.connect([this] { triggerAsyncUpdate(); });
        netConn_ = facade_.networkSession().changed.connect([this] { triggerAsyncUpdate(); });
    }

    ~ConnectionsView() override { cancelPendingUpdate(); }

    void resized() override {}

    void paint(juce::Graphics& g) override {
        g.fillAll(toColour(theme_.colour("color.surface.chrome")));
    }

private:
    void handleAsyncUpdate() override {
        for (auto* c : children_) {
            if (auto* box = dynamic_cast<juce::ComboBox*>(c);
                box != nullptr && box->isPopupActive()) {
                return;
            }
        }
        rebuild();
    }

    float num(const char* token) const { return theme_.number(token); }

    template <typename T>
    T& add(std::unique_ptr<T> c) {
        auto& ref = *c;
        addAndMakeVisible(ref);
        children_.add(c.release());
        return ref;
    }

    juce::Label& label(const juce::String& s, juce::Rectangle<int> r, const char* colour,
                       const char* size = "type.size.md") {
        auto& l = add(std::make_unique<juce::Label>());
        l.setText(s, juce::dontSendNotification);
        l.setFont(juce::FontOptions(num(size)));
        l.setColour(juce::Label::textColourId, toColour(theme_.colour(colour)));
        l.setBounds(r);
        return l;
    }

    juce::TextButton& button(const juce::String& s, juce::Rectangle<int> r,
                             std::function<void()> fn) {
        auto& b = add(std::make_unique<juce::TextButton>(s));
        b.setColour(juce::TextButton::buttonColourId,
                    toColour(theme_.colour("color.surface.raised")));
        b.setColour(juce::TextButton::textColourOffId,
                    toColour(theme_.colour("color.text.primary")));
        b.onClick = std::move(fn);
        b.setBounds(r);
        return b;
    }

    void section(juce::Rectangle<int>& area, const char* title) {
        const auto h = static_cast<int>(num("component.chrome.sectionHeaderHeight"));
        label(title, area.removeFromTop(h), "color.text.secondary", "type.size.sm");
    }

    void endpointRow(juce::Rectangle<int>& area, bool input) {
        const auto row = static_cast<int>(num("component.chrome.inputHeight"));
        const auto gap = static_cast<int>(num("space.2"));
        const auto selected = input ? facade_.selectedInput() : facade_.selectedOutput();
        const auto status = input ? facade_.inputStatus() : facade_.outputStatus();
        auto& refs = input ? inRefs_ : outRefs_;
        refs.clear();

        auto line = area.removeFromTop(row);
        label(input ? "Input" : "Output",
              line.removeFromLeft(static_cast<int>(num("component.chrome.endpointLabelWidth"))),
              "color.text.secondary");
        auto& box = add(std::make_unique<juce::ComboBox>());
        box.setBounds(line);
        box.addItem("None", 1);

        const auto dir = input ? routing::Direction::input : routing::Direction::output;
        std::vector<routing::EndpointInfo> listed;
        for (const auto& e : facade_.endpoints()) {
            if (e.direction == dir) {
                listed.push_back(e);
            }
        }
        std::sort(listed.begin(), listed.end(),
                  [](const auto& a, const auto& b) { return a.ref.name < b.ref.name; });
        int pick = 1;
        const bool isListed =
            selected && std::any_of(listed.begin(), listed.end(), [&](const auto& e) {
                return e.ref.identifier == selected->identifier;
            });
        if (selected && !isListed) {  // missing: first, selected, "<name> (not connected)"
            refs.push_back(*selected);
            pick = 2;
            box.addItem(text(selected->name) + " (not connected)", pick);
        }
        for (const auto& e : listed) {
            refs.push_back(e.ref);
            const int id = static_cast<int>(refs.size()) + 1;
            box.addItem(e.ownVirtual ? juce::String("MidiSurface (this app)") : text(e.ref.name),
                        id);
            if (selected && selected->identifier == e.ref.identifier) {
                pick = id;
            }
        }
        box.setSelectedId(pick, juce::dontSendNotification);
        box.onChange = [this, &box, input] { choose(box, input); };

        auto st = area.removeFromTop(static_cast<int>(num("space.6")));
        label(statusText(status),
              st.withTrimmedLeft(static_cast<int>(num("component.chrome.endpointLabelWidth"))),
              "color.text.secondary", "type.size.sm");
        area.removeFromTop(gap);
    }

    void rebuild() {
        message_ = nullptr;
        children_.clear();
        const auto pad = static_cast<int>(num("space.3"));
        const auto row = static_cast<int>(num("component.chrome.inputHeight"));
        const auto gap = static_cast<int>(num("space.2"));
        const auto width = static_cast<int>(num("component.chrome.dialogWidth"));
        auto area = juce::Rectangle<int>(0, 0, width, kUnboundedHeight).reduced(pad);
        const int top = area.getY();
        const bool library = facade_.mode() == application::Mode::library;

        if (library) {
            label("Open a project to assign its ports.", area.removeFromTop(row),
                  "color.text.secondary");
        } else {
            section(area, "This project");
            endpointRow(area, true);
            endpointRow(area, false);
        }

        section(area, "Devices and transports");
        if (juce::BluetoothMidiDevicePairingDialogue::isAvailable()) {
            button(juce::String::fromUTF8("Bluetooth MIDI…"), area.removeFromTop(row),
                   [] { juce::BluetoothMidiDevicePairingDialogue::open(); });
            area.removeFromTop(gap);
        }

        auto& net = facade_.networkSession();
        if (net.available()) {
            const auto state = net.state();
            auto& toggle = add(std::make_unique<juce::ToggleButton>("Network session"));
            toggle.setColour(juce::ToggleButton::textColourId,
                             toColour(theme_.colour("color.text.primary")));
            toggle.setColour(juce::ToggleButton::tickColourId,
                             toColour(theme_.colour("color.accent.default")));
            toggle.setToggleState(state.enabled, juce::dontSendNotification);
            toggle.setBounds(area.removeFromTop(row));
            toggle.onClick = [this, &toggle] {
                facade_.setNetworkSessionEnabled(toggle.getToggleState());  // saved (T-087)
            };
            if (state.enabled) {
                label("Session name: " + text(state.sessionName), area.removeFromTop(row),
                      "color.text.secondary");
                for (const auto& peer : state.peers) {
                    auto line = area.removeFromTop(row);
                    const auto name = peer.name;
                    const bool connected = peer.connected;
                    button(
                        connected ? "Disconnect" : "Connect",
                        line.removeFromRight(static_cast<int>(num("component.chrome.tabMinWidth"))),
                        [this, name, connected] { peerAction(name, connected); });
                    label(text(name) + (connected ? " (connected)" : ""), line,
                          "color.text.primary");
                }
            }
            area.removeFromTop(gap);
        }

        label("Virtual ports: " + juce::String(facade_.virtualPortsOpen()
                                                   ? "Available to other apps"
                                                   : "Unavailable"),
              area.removeFromTop(row), "color.text.secondary");

        message_ = &label({}, area.removeFromTop(row), "color.state.error", "type.size.sm");
        setSize(width, area.getY() - top + (2 * pad));
    }

    void peerAction(const std::string& name, bool connected) {
        auto& net = facade_.networkSession();
        const auto r = connected ? net.disconnect(name) : net.connect(name);
        if (!r.ok() && message_ != nullptr) {
            message_->setText(text(r.error().message), juce::dontSendNotification);
        }
    }

    void choose(juce::ComboBox& box, bool input) {
        const auto& refs = input ? inRefs_ : outRefs_;
        std::optional<routing::EndpointRef> e;
        if (const auto id = box.getSelectedId(); id >= 2) {
            e = refs[static_cast<std::size_t>(id - 2)];
        }
        const auto result = input ? facade_.selectInput(e) : facade_.selectOutput(e);
        if (!result.ok() && message_ != nullptr) {
            message_->setText(text(result.error().message), juce::dontSendNotification);
        }
    }

    application::AppFacade& facade_;
    const design::ResolvedTheme& theme_;
    juce::OwnedArray<juce::Component> children_;
    juce::Label* message_ = nullptr;
    std::vector<routing::EndpointRef> inRefs_, outRefs_;
    foundation::Connection conn_, netConn_;
};

}  // namespace

void showConnections(application::AppFacade& facade, const design::ResolvedTheme& theme,
                     juce::Component& anchor) {
    juce::CallOutBox::launchAsynchronously(std::make_unique<ConnectionsView>(facade, theme),
                                           anchor.getScreenBounds(), nullptr);
}

}  // namespace ms::ui_juce
