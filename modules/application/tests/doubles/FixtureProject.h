#pragma once

// The "Demo" fixture the application tests open (the app itself seeds the "MIDI Mixer" project):
// one page with a knob, faders, buttons, an XY pad and drum pads, so tests have every control type.

#include "ms/model/Operations.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace ms::application {

namespace fixture {

inline model::Binding binding(std::string source, model::Direction direction,
                              model::BindingTarget message) {
    return model::Binding{model::BindingId{"binding-1"}, std::move(source), direction, message, {}};
}

inline model::Control control(std::string id, std::string type, std::string name,
                              std::vector<model::Binding> bindings, model::PropertyBag props = {}) {
    if (type != "label") {
        props = props.with("label", name);
    }
    return model::Control{model::ControlId{std::move(id)},
                          std::move(type),
                          std::move(name),
                          std::move(props),
                          {},
                          std::move(bindings),
                          {}};
}

inline model::CcSpec cc(std::uint8_t controller) { return model::CcSpec{{}, controller}; }

}  // namespace fixture

[[nodiscard]] inline model::Project createFixtureProject() {
    using fixture::binding;
    using fixture::cc;
    using fixture::control;
    using model::Direction;
    model::Project project = model::newProject("Demo");
    // newProject gives one page and the "default" 1024x768 variant (model/Operations.h); the demo
    // fills them in, so it does not depend on what newProject names them beyond that.
    project.meta.name = "Demo";
    if (project.layoutVariants.empty()) {
        project.layoutVariants.push_back(model::LayoutVariant{
            model::LayoutVariantId{"default"}, "Default", 1024, 768, model::FitMode::contain, {}});
    }
    if (project.pages.empty()) {
        project.pages.push_back(model::Page{model::PageId{"page-1"}, "Page 1", {}, {}, {}});
    }
    const auto variant = project.layoutVariants.front().id;

    auto xy = binding("x", Direction::inout, cc(1));
    auto y = binding("y", Direction::inout, cc(2));
    y.id = model::BindingId{"binding-2"};

    model::PropertyBag horizontal;
    horizontal = horizontal.with("orientation", std::string{"horizontal"});
    horizontal = horizontal.with("defaultValue", 0.5);  // pitch bend rests in the centre

    const std::vector<std::pair<model::Control, model::Placement>> items{
        {control("label-1", "label", "Title", {},
                 model::PropertyBag{}.with("text", std::string{"Demo"})),
         {32, 24, 400, 40}},
        {control("knob-1", "knob", "Cutoff", {binding("value", Direction::inout, cc(74))}),
         {32, 96, 120, 140}},
        {control("fader-1", "fader", "Volume", {binding("value", Direction::inout, cc(7))}),
         {184, 96, 80, 400}},
        {control("fader-2", "fader", "Pitch",
                 {binding("value", Direction::inout, model::PitchBendSpec{})}, horizontal),
         {32, 528, 432, 80}},
        {control("button-1", "button", "Sustain", {binding("value", Direction::inout, cc(64))},
                 model::PropertyBag{}.with("behavior", std::string{"toggle"})),
         {32, 264, 120, 96}},
        {control("button-2", "button", "Program 1",
                 {binding("value", Direction::out, model::ProgramChangeSpec{{}, std::uint8_t{1}})},
                 model::PropertyBag{}.with("behavior", std::string{"trigger"})),
         {32, 392, 120, 96}},
        {control("xyPad-1", "xyPad", "XY", {xy, y}), {496, 96, 496, 400}},
        {control("drumPad-1", "drumPad", "Kick",
                 {binding("value", Direction::out, model::NoteSpec{{}, std::uint8_t{36}})}),
         {496, 528, 232, 200}},
        {control("drumPad-2", "drumPad", "Snare",
                 {binding("value", Direction::out, model::NoteSpec{{}, std::uint8_t{38}})}),
         {760, 528, 232, 200}},
    };

    auto& page = project.pages.front();
    model::PageLayout layout;
    for (const auto& [c, placement] : items) {
        layout.placements.emplace_back(c.id, placement);
        page.controls.push_back(c);
    }
    page.layouts = {{variant, std::move(layout)}};
    return project;
}

}  // namespace ms::application
