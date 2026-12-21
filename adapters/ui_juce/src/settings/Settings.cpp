#include "ms/ui_juce/settings/Settings.h"

#include "monitor/Panel.h"

#include "ms/storage/ProjectCodec.h"
#include "ms/ui_juce/render/Render.h"

#include <optional>
#include <vector>

namespace ms::ui_juce {
namespace {

// Bundled components and their notices (docs/LICENSING.md §3; Catch2 is test-only, not shipped).
constexpr const char* kLicences =
    "MidiSurface\n"
    "Copyright the MidiSurface authors. Licensed under the Apache License, Version 2.0.\n"
    "\n"
    "JUCE\n"
    "Copyright (c) Raw Material Software Limited.\n"
    "Used under the JUCE 9 End User Licence Agreement (https://juce.com/legal/juce-9-licence/).\n"
    "\n"
    "nlohmann/json\n"
    "MIT License\n"
    "\n"
    "Copyright (c) 2013-2025 Niels Lohmann\n"
    "\n"
    "Permission is hereby granted, free of charge, to any person obtaining a copy\n"
    "of this software and associated documentation files (the \"Software\"), to deal\n"
    "in the Software without restriction, including without limitation the rights\n"
    "to use, copy, modify, merge, publish, distribute, sublicense, and/or sell\n"
    "copies of the Software, and to permit persons to whom the Software is\n"
    "furnished to do so, subject to the following conditions:\n"
    "\n"
    "The above copyright notice and this permission notice shall be included in all\n"
    "copies or substantial portions of the Software.\n"
    "\n"
    "THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR\n"
    "IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,\n"
    "FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE\n"
    "AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER\n"
    "LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,\n"
    "OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE\n"
    "SOFTWARE.\n";

// Settings panel (UI_UX_SPEC §9.3, UX-SET-01, -02): default endpoint menus written immediately,
// About, and the licences page it pushes (Back returns).
class SettingsView final : public juce::Component {
public:
    explicit SettingsView(const UiDeps& deps) : facade_(deps.facade), theme_(deps.theme) {
        const auto secondary = toColour(theme_.colour("color.text.secondary"));
        for (auto* l : {&endpointsHeader_, &aboutHeader_, &inLabel_, &outLabel_, &about_}) {
            l->setColour(juce::Label::textColourId, secondary);
            addAndMakeVisible(*l);
        }
        about_.setColour(juce::Label::textColourId, toColour(theme_.colour("color.text.primary")));
        endpointsHeader_.setText("DEFAULT MIDI ENDPOINTS (for projects not yet mapped here)",
                                 juce::dontSendNotification);
        aboutHeader_.setText("ABOUT", juce::dontSendNotification);
        inLabel_.setText("Input", juce::dontSendNotification);
        outLabel_.setText("Output", juce::dontSendNotification);
        juce::String version;
        if (auto* app = juce::JUCEApplication::getInstance()) {
            version = app->getApplicationVersion();
        }
        about_.setText("MidiSurface " + version +
                           juce::String::fromUTF8(" \u00b7 project format ") +
                           juce::String(storage::kCurrentSchemaVersion),
                       juce::dontSendNotification);
        addAndMakeVisible(inBox_);
        addAndMakeVisible(outBox_);
        addAndMakeVisible(licencesButton_);
        addChildComponent(back_);
        addChildComponent(licences_);
        inBox_.onChange = [this] { choose(); };
        outBox_.onChange = [this] { choose(); };
        licencesButton_.onClick = [this] { showLicences(true); };
        back_.onClick = [this] { showLicences(false); };
        licences_.setMultiLine(true);
        licences_.setReadOnly(true);
        licences_.setScrollbarsShown(true);
        licences_.setText(kLicences, false);
        refresh();
        conn_ = facade_.changed.connect([this] {
            if (!inBox_.isPopupActive() && !outBox_.isPopupActive()) {
                refresh();
            }
        });
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(toColour(theme_.colour("color.surface.chrome")));
    }

    void resized() override {
        const int gap = juce::roundToInt(theme_.number("space.3"));
        const int header = juce::roundToInt(theme_.number("component.chrome.sectionHeaderHeight"));
        const int row = juce::roundToInt(theme_.number("component.chrome.rowHeight"));
        const int input = juce::roundToInt(theme_.number("component.chrome.inputHeight"));
        auto r = getLocalBounds().reduced(gap);
        if (licences_.isVisible()) {
            back_.setBounds(r.removeFromTop(input).removeFromLeft(row * 2));
            r.removeFromTop(gap);
            licences_.setBounds(r);
            return;
        }
        endpointsHeader_.setBounds(r.removeFromTop(header));
        auto line = [&](juce::Label& l, juce::ComboBox& b) {
            auto lr = r.removeFromTop(row);
            l.setBounds(lr.removeFromLeft(row * 2));
            b.setBounds(lr.withSizeKeepingCentre(lr.getWidth(), input));
        };
        line(inLabel_, inBox_);
        line(outLabel_, outBox_);
        r.removeFromTop(gap);
        aboutHeader_.setBounds(r.removeFromTop(header));
        about_.setBounds(r.removeFromTop(row));
        licencesButton_.setBounds(r.removeFromTop(row).withSizeKeepingCentre(r.getWidth(), input));
    }

private:
    // UX-SET-01 menu: id 1 = "All devices" (a default has no None), then the endpoints of `dir`
    // (the own virtual port as "MidiSurface (this app)"), then a default no longer listed as
    // "<name> (not connected)".
    void fill(juce::ComboBox& box, std::vector<routing::EndpointRef>& refs, routing::Direction dir,
              const std::optional<routing::EndpointRef>& selected) {
        refs.clear();
        box.clear(juce::dontSendNotification);
        box.addItem("All devices", 1);
        int pick = 1;
        for (const auto& e : facade_.endpoints()) {
            if (e.direction != dir) {
                continue;
            }
            refs.push_back(e.ref);
            const int id = static_cast<int>(refs.size()) + 1;
            box.addItem(e.ownVirtual ? juce::String("MidiSurface (this app)") : e.ref.name, id);
            if (selected && selected->identifier == e.ref.identifier) {
                pick = id;
            }
        }
        if (selected && !routing::isAllDevices(*selected) && pick == 1) {
            refs.push_back(*selected);
            pick = static_cast<int>(refs.size()) + 1;
            box.addItem(selected->name + " (not connected)", pick);
        }
        box.setSelectedId(pick, juce::dontSendNotification);
    }

    void refresh() {
        fill(inBox_, inRefs_, routing::Direction::input, facade_.defaultInput());
        fill(outBox_, outRefs_, routing::Direction::output, facade_.defaultOutput());
    }

    static std::optional<routing::EndpointRef>
    chosen(const juce::ComboBox& box, const std::vector<routing::EndpointRef>& refs) {
        if (const auto id = box.getSelectedId(); id >= 2) {
            return refs[static_cast<std::size_t>(id - 2)];
        }
        return routing::allDevices();
    }

    void choose() {
        const auto result =
            facade_.setDefaultEndpoints(chosen(inBox_, inRefs_), chosen(outBox_, outRefs_));
        if (!result.ok()) {
            about_.setText(result.error().message, juce::dontSendNotification);
        }
        refresh();
    }

    void showLicences(bool on) {
        for (juce::Component* c : std::initializer_list<juce::Component*>{
                 &endpointsHeader_, &aboutHeader_, &inLabel_, &outLabel_, &about_, &inBox_,
                 &outBox_, &licencesButton_}) {
            c->setVisible(!on);
        }
        back_.setVisible(on);
        licences_.setVisible(on);
        resized();
    }

    application::AppFacade& facade_;
    const design::ResolvedTheme& theme_;
    juce::Label endpointsHeader_, aboutHeader_, inLabel_, outLabel_, about_;
    juce::ComboBox inBox_, outBox_;
    juce::TextButton licencesButton_{"Open-source licences"}, back_{"Back"};
    juce::TextEditor licences_;
    std::vector<routing::EndpointRef> inRefs_, outRefs_;
    foundation::Connection conn_;
};

}  // namespace

void showSettings(const UiDeps& deps, juce::Component& anchor) {
    const int width = juce::roundToInt(deps.theme.number("component.chrome.dialogWidth"));
    // ponytail: token missing, the settings window height (macOS): ten rows
    const int height = juce::roundToInt(deps.theme.number("component.chrome.rowHeight")) * 10;
    showPanel(anchor, "Settings", std::make_unique<SettingsView>(deps), {0, 0, width, height},
              deps.theme);
}

}  // namespace ms::ui_juce
