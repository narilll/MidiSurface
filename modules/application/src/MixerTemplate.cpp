#include "MixerTemplate.h"

#include "ms/application/AppFacade.h"
#include "ms/model/Operations.h"

#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace ms::application {

namespace {

using model::Direction;

// `colour` is the function colour (Night Desk U1): knobs amber, mute yellow, rec red, faders and
// bank white, solo blue.
model::Control control(std::string id, std::string type, std::string name,
                       model::BindingTarget message, const char* colour,
                       model::PropertyBag props = {}) {
    if (props.find("label") == nullptr) {
        props = props.with("label", name);
    }
    std::vector<model::Binding> bindings{
        model::Binding{model::BindingId{"binding-1"}, "value", Direction::inout, message, {}}};
    model::Style style;
    style.color = colour;
    return model::Control{model::ControlId{std::move(id)},
                          std::move(type),
                          std::move(name),
                          std::move(props),
                          std::move(style),
                          std::move(bindings),
                          {}};
}

model::CcSpec cc(int controller) {
    return model::CcSpec{{}, static_cast<std::uint8_t>(controller)};
}
model::NoteSpec note(int number) { return model::NoteSpec{{}, static_cast<std::uint8_t>(number)}; }

model::PropertyBag momentary() {
    return model::PropertyBag{}.with("behavior", std::string{"momentary"});
}

model::PropertyBag volume() {
    return model::PropertyBag{}
        .with("scale", std::string{"liveVolume"})
        .with("defaultValue", 108.0 / 127.0)  // Live's 0 dB is CC 108
        .with("doubleTapReset", true);
}

// First CC of each strip's knobs A, B, C; the fader is the one after C.
constexpr std::array<int, 8> kStripCc{16, 20, 24, 28, 46, 50, 54, 58};

}  // namespace

model::Project createMixerTemplate(std::string name) {
    model::Project project = model::newProject(std::move(name));
    project.meta.author = kBuiltinAuthor;
    const auto variant = project.layoutVariants.front().id;

    std::vector<std::pair<model::Control, model::Placement>> items;
    for (int i = 0; i < 8; ++i) {
        const auto n = std::to_string(i + 1);
        const std::int32_t x = 32 + i * 112;
        const int base = kStripCc[static_cast<std::size_t>(i)];
        for (const int k : {0, 1, 2}) {
            const char letter = static_cast<char>('A' + k);
            items.push_back({control("knob-" + n + "-" + static_cast<char>('a' + k), "knob",
                                     n + letter, cc(base + k), "palette.amber"),
                             {x, 24 + k * 104, 96, 96}});
        }
        items.push_back({control("mute-" + n, "button", "Mute " + n, note(1 + i * 3),
                                 "palette.yellow", momentary()),
                         {x, 344, 96, 56}});
        items.push_back(
            {control("rec-" + n, "button", "Rec " + n, note(3 + i * 3), "palette.red", momentary()),
             {x, 408, 96, 56}});
        items.push_back(
            {control("fader-" + n, "fader", "Ch " + n, cc(base + 3), "palette.white", volume()),
             {x, 480, 96, 264}});
    }
    items.push_back({control("bank-left", "button", "Bank Left", note(25), "palette.white",
                             momentary().with("label", std::string{"Bank <"})),
                     {928, 24, 80, 56}});
    items.push_back({control("bank-right", "button", "Bank Right", note(26), "palette.white",
                             momentary().with("label", std::string{"Bank >"})),
                     {928, 88, 80, 56}});
    items.push_back({control("solo", "button", "Solo", note(27), "palette.blue", momentary()),
                     {928, 152, 80, 56}});
    items.push_back({control("fader-master", "fader", "Master", cc(62), "palette.white", volume()),
                     {928, 480, 80, 264}});

    project.pages.clear();
    auto& page =
        project.pages.emplace_back(model::Page{model::PageId{"page-1"}, "Mixer", {}, {}, {}});
    model::PageLayout layout;
    for (const auto& [c, placement] : items) {
        layout.placements.emplace_back(c.id, placement);
        page.controls.push_back(c);
    }
    page.layouts = {{variant, std::move(layout)}};
    return project;
}

}  // namespace ms::application
