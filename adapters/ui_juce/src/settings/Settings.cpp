#include "ms/ui_juce/settings/Settings.h"

#include "monitor/Panel.h"

#include "ms/storage/ProjectCodec.h"
#include "ms/ui_juce/render/Render.h"

#include <optional>
#include <vector>

namespace ms::ui_juce {
namespace {

// Bundled components and their notices (docs/LICENSING.md §3; Catch2 is test-only, not shipped;
// the two OFL fonts are ADR-20).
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
    "SOFTWARE.\n"
    "\n"
    "Ableton Live volume curve data (gain-stage, github.com/2slabs/gain-stage)\n"
    "MIT License\n"
    "\n"
    "Copyright (c) 2026 2SLABS, LLC\n"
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
    "SOFTWARE.\n"
    "\n"
    "Barlow Semi Condensed (fonts)\n"
    "Copyright 2017 The Barlow Project Authors (https://github.com/jpt/barlow)\n"
    "\n"
    "JetBrains Mono (fonts)\n"
    "Copyright 2020 The JetBrains Mono Project Authors "
    "(https://github.com/JetBrains/JetBrainsMono)\n"
    "\n"
    "Both fonts are licensed under the SIL Open Font License, Version 1.1:\n"
    "\n"
    "This Font Software is licensed under the SIL Open Font License, Version 1.1.\n"
    "This license is copied below, and is also available with a FAQ at:\n"
    "https://scripts.sil.org/OFL\n"
    "\n"
    "\n"
    "-----------------------------------------------------------\n"
    "SIL OPEN FONT LICENSE Version 1.1 - 26 February 2007\n"
    "-----------------------------------------------------------\n"
    "\n"
    "PREAMBLE\n"
    "The goals of the Open Font License (OFL) are to stimulate worldwide\n"
    "development of collaborative font projects, to support the font creation\n"
    "efforts of academic and linguistic communities, and to provide a free and\n"
    "open framework in which fonts may be shared and improved in partnership\n"
    "with others.\n"
    "\n"
    "The OFL allows the licensed fonts to be used, studied, modified and\n"
    "redistributed freely as long as they are not sold by themselves. The\n"
    "fonts, including any derivative works, can be bundled, embedded, \n"
    "redistributed and/or sold with any software provided that any reserved\n"
    "names are not used by derivative works. The fonts and derivatives,\n"
    "however, cannot be released under any other type of license. The\n"
    "requirement for fonts to remain under this license does not apply\n"
    "to any document created using the fonts or their derivatives.\n"
    "\n"
    "DEFINITIONS\n"
    "\"Font Software\" refers to the set of files released by the Copyright\n"
    "Holder(s) under this license and clearly marked as such. This may\n"
    "include source files, build scripts and documentation.\n"
    "\n"
    "\"Reserved Font Name\" refers to any names specified as such after the\n"
    "copyright statement(s).\n"
    "\n"
    "\"Original Version\" refers to the collection of Font Software components as\n"
    "distributed by the Copyright Holder(s).\n"
    "\n"
    "\"Modified Version\" refers to any derivative made by adding to, deleting,\n"
    "or substituting -- in part or in whole -- any of the components of the\n"
    "Original Version, by changing formats or by porting the Font Software to a\n"
    "new environment.\n"
    "\n"
    "\"Author\" refers to any designer, engineer, programmer, technical\n"
    "writer or other person who contributed to the Font Software.\n"
    "\n"
    "PERMISSION & CONDITIONS\n"
    "Permission is hereby granted, free of charge, to any person obtaining\n"
    "a copy of the Font Software, to use, study, copy, merge, embed, modify,\n"
    "redistribute, and sell modified and unmodified copies of the Font\n"
    "Software, subject to the following conditions:\n"
    "\n"
    "1) Neither the Font Software nor any of its individual components,\n"
    "in Original or Modified Versions, may be sold by itself.\n"
    "\n"
    "2) Original or Modified Versions of the Font Software may be bundled,\n"
    "redistributed and/or sold with any software, provided that each copy\n"
    "contains the above copyright notice and this license. These can be\n"
    "included either as stand-alone text files, human-readable headers or\n"
    "in the appropriate machine-readable metadata fields within text or\n"
    "binary files as long as those fields can be easily viewed by the user.\n"
    "\n"
    "3) No Modified Version of the Font Software may use the Reserved Font\n"
    "Name(s) unless explicit written permission is granted by the corresponding\n"
    "Copyright Holder. This restriction only applies to the primary font name as\n"
    "presented to the users.\n"
    "\n"
    "4) The name(s) of the Copyright Holder(s) or the Author(s) of the Font\n"
    "Software shall not be used to promote, endorse or advertise any\n"
    "Modified Version, except to acknowledge the contribution(s) of the\n"
    "Copyright Holder(s) and the Author(s) or with their explicit written\n"
    "permission.\n"
    "\n"
    "5) The Font Software, modified or unmodified, in part or in whole,\n"
    "must be distributed entirely under this license, and must not be\n"
    "distributed under any other license. The requirement for fonts to\n"
    "remain under this license does not apply to any document created\n"
    "using the Font Software.\n"
    "\n"
    "TERMINATION\n"
    "This license becomes null and void if any of the above conditions are\n"
    "not met.\n"
    "\n"
    "DISCLAIMER\n"
    "THE FONT SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND,\n"
    "EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO ANY WARRANTIES OF\n"
    "MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT\n"
    "OF COPYRIGHT, PATENT, TRADEMARK, OR OTHER RIGHT. IN NO EVENT SHALL THE\n"
    "COPYRIGHT HOLDER BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,\n"
    "INCLUDING ANY GENERAL, SPECIAL, INDIRECT, INCIDENTAL, OR CONSEQUENTIAL\n"
    "DAMAGES, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING\n"
    "FROM, OUT OF THE USE OR INABILITY TO USE THE FONT SOFTWARE OR FROM\n"
    "OTHER DEALINGS IN THE FONT SOFTWARE.\n";

// Settings panel (UI_UX_SPEC §9.3, UX-SET-01, -02): default endpoint menus written immediately,
// About, and the licences page it pushes (Back returns).
class SettingsView final : public juce::Component {
public:
    explicit SettingsView(const UiDeps& deps)
        : facade_(deps.facade), theme_(deps.theme), hosted_(deps.hosted) {
        const auto secondary = toColour(theme_.colour("color.text.secondary"));
        for (auto* l : {&endpointsHeader_, &aboutHeader_, &inLabel_, &outLabel_, &about_,
                        &performanceHeader_, &tempoLabel_, &tempoValue_, &notShared_}) {
            l->setColour(juce::Label::textColourId, secondary);
            addAndMakeVisible(*l);
        }
        about_.setColour(juce::Label::textColourId, toColour(theme_.colour("color.text.primary")));
        endpointsHeader_.setText("DEFAULT MIDI ENDPOINTS (for projects not yet mapped here)",
                                 juce::dontSendNotification);
        performanceHeader_.setText("PERFORMANCE", juce::dontSendNotification);
        tempoLabel_.setText("Repeat tempo", juce::dontSendNotification);
        tempoValue_.setJustificationType(juce::Justification::centred);
        haptics_.setButtonText("Haptic feedback");
        haptics_.setToggleState(facade_.hapticsEnabled(), juce::dontSendNotification);
        haptics_.onClick = [this] { facade_.setHapticsEnabled(haptics_.getToggleState()); };
        tempoDown_.setRepeatSpeed(400, 60);
        tempoUp_.setRepeatSpeed(400, 60);
        tempoDown_.onClick = [this] { facade_.setRepeatTempo(facade_.repeatTempo() - 1); };
        tempoUp_.onClick = [this] { facade_.setRepeatTempo(facade_.repeatTempo() + 1); };
        addChildComponent(haptics_);
        haptics_.setVisible(facade_.hapticsAvailable());  // shown only where the device has it
        addAndMakeVisible(tempoDown_);
        addAndMakeVisible(tempoUp_);
        aboutHeader_.setText("ABOUT", juce::dontSendNotification);
        inLabel_.setText("Input", juce::dontSendNotification);
        outLabel_.setText("Output", juce::dontSendNotification);
        juce::String version;
        if (auto* app = juce::JUCEApplication::getInstance()) {
            version = app->getApplicationVersion();
        }
        notShared_.setText(deps.hosted && !deps.libraryShared ? "Library not shared with the app"
                                                              : "",
                           juce::dontSendNotification);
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
        showEndpoints();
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
        if (!hosted_) {  // the host does the routing
            endpointsHeader_.setBounds(r.removeFromTop(header));
            auto line = [&](juce::Label& l, juce::ComboBox& b) {
                auto lr = r.removeFromTop(row);
                l.setBounds(lr.removeFromLeft(row * 2));
                b.setBounds(lr.withSizeKeepingCentre(lr.getWidth(), input));
            };
            line(inLabel_, inBox_);
            line(outLabel_, outBox_);
            r.removeFromTop(gap);
        }
        performanceHeader_.setBounds(r.removeFromTop(header));
        if (haptics_.isVisible()) {
            haptics_.setBounds(r.removeFromTop(row).withSizeKeepingCentre(r.getWidth(), input));
        }
        auto tempo = r.removeFromTop(row);
        tempoLabel_.setBounds(tempo.removeFromLeft(row * 2));
        tempoDown_.setBounds(tempo.removeFromLeft(input).withSizeKeepingCentre(input, input));
        tempoValue_.setBounds(tempo.removeFromLeft(row * 2));
        tempoUp_.setBounds(tempo.removeFromLeft(input).withSizeKeepingCentre(input, input));
        r.removeFromTop(gap);
        aboutHeader_.setBounds(r.removeFromTop(header));
        about_.setBounds(r.removeFromTop(row));
        if (notShared_.getText().isNotEmpty()) {
            notShared_.setBounds(r.removeFromTop(row));
        }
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

    // Hosted: no Input/Output (the host routes); shown again only by the app's own Settings.
    void showEndpoints(bool licencesOn = false) {
        for (juce::Component* c : std::initializer_list<juce::Component*>{
                 &endpointsHeader_, &inLabel_, &outLabel_, &inBox_, &outBox_}) {
            c->setVisible(!hosted_ && !licencesOn);
        }
    }

    void refresh() {
        tempoValue_.setText(juce::String(facade_.repeatTempo()) + " BPM",
                            juce::dontSendNotification);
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
                 &outBox_, &licencesButton_, &performanceHeader_, &tempoLabel_, &tempoValue_,
                 &tempoDown_, &tempoUp_}) {
            c->setVisible(!on);
        }
        haptics_.setVisible(!on && facade_.hapticsAvailable());
        showEndpoints(on);
        notShared_.setVisible(!on && notShared_.getText().isNotEmpty());
        back_.setVisible(on);
        licences_.setVisible(on);
        resized();
    }

    application::AppFacade& facade_;
    const design::ResolvedTheme& theme_;
    bool hosted_;
    juce::Label notShared_;
    juce::Label endpointsHeader_, aboutHeader_, inLabel_, outLabel_, about_, performanceHeader_,
        tempoLabel_, tempoValue_;
    juce::ToggleButton haptics_;
    juce::TextButton tempoDown_{juce::String::fromUTF8("\u2212")}, tempoUp_{"+"};
    juce::ComboBox inBox_, outBox_;
    juce::TextButton licencesButton_{"Open-source licences"}, back_{"Back"};
    juce::TextEditor licences_;
    std::vector<routing::EndpointRef> inRefs_, outRefs_;
    foundation::Connection conn_;
};

}  // namespace

void showSettings(const UiDeps& deps, juce::Component& anchor) {
    const int width = juce::roundToInt(deps.theme.number("component.chrome.dialogWidth"));
    // ponytail: token missing, the settings window height (macOS): eleven rows
    const int height = juce::roundToInt(deps.theme.number("component.chrome.rowHeight")) * 11;
    showPanel(anchor, "Settings", std::make_unique<SettingsView>(deps), {0, 0, width, height},
              deps.theme, deps.hosted);
}

}  // namespace ms::ui_juce
