#include "ms/editing/Commands.h"

#include "ms/model/Operations.h"

#include <algorithm>
#include <set>
#include <utility>

namespace ms::editing {

namespace {

foundation::Error fail(std::string code, std::string message) {
    return foundation::Error{
        foundation::ErrorCategory::validation, std::move(code), std::move(message), "", {}};
}

foundation::Error unknownControl(const model::ControlId& id) {
    return fail("edit.unknown_control", "no control '" + id.value() + "'");
}

bool hasVariant(const model::Project& p, const model::LayoutVariantId& v) {
    return std::any_of(p.layoutVariants.begin(), p.layoutVariants.end(),
                       [&](const auto& lv) { return lv.id == v; });
}

// The control's id and what to apply to a copy of it.
template <class F>
foundation::Result<model::Project> editControl(const model::Project& project,
                                               const model::ControlId& id, F&& edit) {
    const auto path = model::findControl(project, id);
    if (!path) {
        return unknownControl(id);
    }
    model::Control c = *model::controlAt(project, *path);
    std::forward<F>(edit)(c);
    return model::withControl(project, *path, std::move(c));
}

std::size_t pageOf(const model::Project& project, const model::ControlId& id) {
    const auto found = model::findControl(project, id);
    return found ? found->page : 0;
}

}  // namespace

AddControlCommand::AddControlCommand(model::PageId page, model::Control control,
                                     model::LayoutVariantId variant, model::Placement placement)
    : page_(std::move(page)), control_(std::move(control)), variant_(std::move(variant)),
      placement_(placement) {}
foundation::Result<model::Project> AddControlCommand::apply(const model::Project& p) const {
    const auto page = std::find_if(p.pages.begin(), p.pages.end(),
                                   [&](const auto& pg) { return pg.id == page_; });
    if (page == p.pages.end()) {
        return fail("edit.unknown_page", "no page '" + page_.value() + "'");
    }
    if (!hasVariant(p, variant_)) {
        return fail("edit.unknown_variant", "no layout variant '" + variant_.value() + "'");
    }
    model::Project out = p;
    auto& target = out.pages[static_cast<std::size_t>(page - p.pages.begin())];
    target.controls.push_back(control_);
    target = model::withPlacement(std::move(target), variant_, control_.id, placement_);
    return out;
}

DeleteControlsCommand::DeleteControlsCommand(std::vector<model::ControlId> controls)
    : controls_(std::move(controls)) {}
foundation::Result<model::Project> DeleteControlsCommand::apply(const model::Project& p) const {
    for (const auto& id : controls_) {
        if (!model::findControl(p, id)) {
            return unknownControl(id);
        }
    }
    model::Project out = p;
    for (const auto& id : controls_) {
        if (const auto path = model::findControl(out, id)) {  // gone already with its container
            out = model::withoutControl(std::move(out), *path);
        }
    }
    return out;
}

MoveControlsCommand::MoveControlsCommand(model::LayoutVariantId variant,
                                         std::vector<model::ControlId> controls, std::int32_t dx,
                                         std::int32_t dy)
    : variant_(std::move(variant)), controls_(std::move(controls)), dx_(dx), dy_(dy) {}
foundation::Result<model::Project> MoveControlsCommand::apply(const model::Project& p) const {
    if (!hasVariant(p, variant_)) {
        return fail("edit.unknown_variant", "no layout variant '" + variant_.value() + "'");
    }
    model::Project out = p;
    for (const auto& id : controls_) {
        const auto path = model::findControl(out, id);
        if (!path) {
            return unknownControl(id);
        }
        auto& page = out.pages[path->page];
        auto placement = model::placementOf(page, variant_, id);
        if (!placement) {
            return fail("edit.not_placed", "control '" + id.value() + "' is not placed");
        }
        placement->x += dx_;
        placement->y += dy_;
        page = model::withPlacement(std::move(page), variant_, id, *placement);
    }
    return out;
}

ResizeControlCommand::ResizeControlCommand(model::LayoutVariantId variant, model::ControlId control,
                                           model::Placement placement)
    : variant_(std::move(variant)), control_(std::move(control)), placement_(placement) {}
foundation::Result<model::Project> ResizeControlCommand::apply(const model::Project& p) const {
    if (!hasVariant(p, variant_)) {
        return fail("edit.unknown_variant", "no layout variant '" + variant_.value() + "'");
    }
    if (!model::findControl(p, control_)) {
        return unknownControl(control_);
    }
    model::Project out = p;
    auto& page = out.pages[pageOf(p, control_)];
    page = model::withPlacement(std::move(page), variant_, control_, placement_);
    return out;
}

SetPropertyCommand::SetPropertyCommand(model::ControlId control, std::string key,
                                       model::PropertyValue value)
    : control_(std::move(control)), key_(std::move(key)), value_(std::move(value)) {}
foundation::Result<model::Project> SetPropertyCommand::apply(const model::Project& p) const {
    return editControl(p, control_,
                       [&](model::Control& c) { c.props = c.props.with(key_, value_); });
}

SetStyleColorCommand::SetStyleColorCommand(model::ControlId control,
                                           std::optional<std::string> paletteRef)
    : control_(std::move(control)), paletteRef_(std::move(paletteRef)) {}
foundation::Result<model::Project> SetStyleColorCommand::apply(const model::Project& p) const {
    return editControl(p, control_, [&](model::Control& c) { c.style.color = paletteRef_; });
}

RenameControlCommand::RenameControlCommand(model::ControlId control, std::string name)
    : control_(std::move(control)), name_(std::move(name)) {}
foundation::Result<model::Project> RenameControlCommand::apply(const model::Project& p) const {
    return editControl(p, control_, [&](model::Control& c) { c.name = name_; });
}

SetBindingsCommand::SetBindingsCommand(model::ControlId control,
                                       std::vector<model::Binding> bindings)
    : control_(std::move(control)), bindings_(std::move(bindings)) {}
foundation::Result<model::Project> SetBindingsCommand::apply(const model::Project& p) const {
    return editControl(p, control_, [&](model::Control& c) { c.bindings = bindings_; });
}

model::Control newControl(const registry::ControlTypeDefinition& type,
                          const model::Project& project) {
    std::set<std::string> ids;
    std::set<int> controllers;
    std::set<int> notes;
    const auto defaultChannel = project.defaults.channel;
    const auto onDefault = [&](const std::optional<std::uint8_t>& ch) {
        return ch.value_or(defaultChannel) == defaultChannel;
    };
    for (const auto& page : project.pages) {
        for (const auto* c : model::controlsInDrawOrder(page)) {
            ids.insert(c->id.value());
            for (const auto& b : c->bindings) {
                if (const auto* cc = std::get_if<model::CcSpec>(&b.message);
                    cc != nullptr && onDefault(cc->channel)) {
                    controllers.insert(cc->controller);
                } else if (const auto* n = std::get_if<model::NoteSpec>(&b.message);
                           n != nullptr && n->note && onDefault(n->channel)) {
                    notes.insert(*n->note);
                }
            }
        }
    }
    model::Control c;
    const std::string id =
        model::newId(type.id, [&](std::string_view s) { return ids.contains(std::string{s}); });
    c.id = model::ControlId{id};
    c.type = type.id;
    c.name = type.displayName + " " + id.substr(type.id.size() + 1);
    if (registry::descriptor(type, "label") != nullptr) {
        c.props = c.props.with("label", c.name);
    }
    const auto lowest = [](std::set<int>& used, int from) {
        int n = from;
        while (used.contains(n) && n < 127) {
            ++n;
        }
        used.insert(n);
        return static_cast<std::uint8_t>(n);
    };
    int index = 1;
    for (const auto& channel : type.channels) {
        model::Binding b;
        b.id = model::BindingId{"b" + std::to_string(index++)};
        b.source = channel.name;
        if (channel.kind == registry::ChannelKind::noteEvents) {
            // Keyboard form on the default channel; inout so incoming notes light the keys.
            b.direction = model::Direction::inout;
            b.message = model::NoteSpec{std::nullopt, std::nullopt};
        } else if (type.id == "drumPad") {
            b.direction = model::Direction::out;
            b.message = model::NoteSpec{std::nullopt, lowest(notes, 36)};
        } else {
            b.direction = model::Direction::inout;
            b.message = model::CcSpec{std::nullopt, lowest(controllers, 20)};
        }
        c.bindings.push_back(std::move(b));
    }
    return c;
}

}  // namespace ms::editing
