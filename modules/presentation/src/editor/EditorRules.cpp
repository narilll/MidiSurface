#include "ms/presentation/editor/EditorRules.h"

#include "ms/editing/Commands.h"
#include "ms/layout/Layout.h"
#include "ms/model/Operations.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
#include <set>
#include <string>
#include <utility>

namespace ms::presentation::editor {

namespace {

using foundation::Error;
using foundation::ErrorCategory;
using foundation::Point;
using foundation::Rect;
using Field = InspectorModel::Field;
using Row = BindingEditorModel::Row;

Error invalid(std::string code, std::string message, std::string path = {}) {
    return Error{
        ErrorCategory::validation, std::move(code), std::move(message), std::move(path), {}};
}

std::string trimmed(std::string_view s) {
    const auto first = s.find_first_not_of(" \t");
    if (first == std::string_view::npos) {
        return {};
    }
    const auto last = s.find_last_not_of(" \t");
    return std::string{s.substr(first, last - first + 1)};
}

std::optional<std::int64_t> parseInteger(std::string_view text) {
    const std::string s = trimmed(text);
    if (s.empty()) {
        return std::nullopt;
    }
    char* end = nullptr;
    errno = 0;
    const long long v = std::strtoll(s.c_str(), &end, 10);
    if (errno != 0 || static_cast<std::size_t>(end - s.c_str()) != s.size()) {
        return std::nullopt;
    }
    return static_cast<std::int64_t>(v);
}

std::optional<double> parseNumber(std::string_view text) {
    const std::string s = trimmed(text);
    if (s.empty()) {
        return std::nullopt;
    }
    char* end = nullptr;
    const double v = std::strtod(s.c_str(), &end);
    if (static_cast<std::size_t>(end - s.c_str()) != s.size() || !std::isfinite(v)) {
        return std::nullopt;
    }
    return v;
}

std::string formatNumber(double v) {
    std::array<char, 32> buf{};
    // Floating-point std::to_chars is unavailable at the macOS 12 / iOS 16 deployment target;
    // snprintf into a bounded buffer is used.
    // NOLINTNEXTLINE(cert-err33-c,cppcoreguidelines-pro-type-vararg): reason above
    std::snprintf(buf.data(), buf.size(), "%.10g", v);
    return buf.data();
}

std::string toText(const model::PropertyValue& v) {
    if (const auto* b = std::get_if<bool>(&v)) {
        return *b ? "true" : "false";
    }
    if (const auto* i = std::get_if<std::int64_t>(&v)) {
        return std::to_string(*i);
    }
    if (const auto* d = std::get_if<double>(&v)) {
        return formatNumber(*d);
    }
    return std::get<std::string>(v);
}

Field::Kind kindOf(registry::PropertyType type) {
    switch (type) {
    case registry::PropertyType::boolean:
        return Field::Kind::toggle;
    case registry::PropertyType::integer:
        return Field::Kind::integer;
    case registry::PropertyType::number:
        return Field::Kind::number;
    case registry::PropertyType::enumeration:
        return Field::Kind::choice;
    case registry::PropertyType::string:
        break;
    }
    return Field::Kind::text;
}

bool hasColorStyle(const registry::ControlTypeDefinition& type) {
    return std::find(type.styleKeys.begin(), type.styleKeys.end(), "color") != type.styleKeys.end();
}

constexpr std::string_view kDefaultColour = "default";

struct Located {
    const model::Control* control = nullptr;
    const model::Page* page = nullptr;
    const model::LayoutVariant* variant = nullptr;
};

Located locate(const model::Project& project, const model::ControlId& id) {
    const auto path = model::findControl(project, id);
    if (!path || project.layoutVariants.empty()) {
        return {};
    }
    return {model::controlAt(project, *path), &project.pages[path->page],
            &project.layoutVariants.front()};
}

std::int32_t clampAxis(std::int32_t pos, std::int32_t size, std::int32_t container) {
    return std::clamp(pos, 0, std::max(0, container - size));
}

}  // namespace

std::array<Rect, 8> handleRects(Rect o, float size) {
    const float cx = o.x + (o.width / 2);
    const float cy = o.y + (o.height / 2);
    const std::array<Point, 8> centres{Point{o.x, o.y},
                                       Point{cx, o.y},
                                       Point{o.right(), o.y},
                                       Point{o.right(), cy},
                                       Point{o.right(), o.bottom()},
                                       Point{cx, o.bottom()},
                                       Point{o.x, o.bottom()},
                                       Point{o.x, cy}};
    std::array<Rect, 8> out{};
    for (std::size_t i = 0; i < centres.size(); ++i) {
        out[i] = Rect{centres[i].x - (size / 2), centres[i].y - (size / 2), size, size};
    }
    return out;
}

std::optional<Handle> handleAt(Rect frame, Rect outline, Point p,
                               control_engine::PointerKind kind) {
    const float hit =
        kind == control_engine::PointerKind::touch ? kHandleHitTouch : kHandleHitPointer;
    if (frame.inset(kHandleInsideLimit).contains(p)) {
        return std::nullopt;  // the body of the control stays movable (UX-HIT-02)
    }
    const auto squares = handleRects(outline, hit);
    // Corners first: they win where hit squares overlap on small controls.
    for (const std::size_t i : {0U, 2U, 4U, 6U, 1U, 3U, 5U, 7U}) {
        if (squares[i].contains(p)) {
            return static_cast<Handle>(i);
        }
    }
    return std::nullopt;
}

registry::SizeRule minimumSize(const registry::ControlTypeDefinition& type,
                               const model::Control& control) {
    auto m = type.minimumSize;
    if (registry::descriptor(type, "orientation") != nullptr &&
        registry::effectiveString(type, control.props, "orientation") == "horizontal") {
        std::swap(m.width, m.height);
    }
    m.width = std::max(m.width, 1);
    m.height = std::max(m.height, 1);
    return m;
}

registry::SizeRule containerSize(const model::Project& project, const model::LayoutVariant& variant,
                                 const model::ControlId& control) {
    const registry::SizeRule canvas{variant.canvasWidth, variant.canvasHeight};
    const auto path = model::findControl(project, control);
    if (!path || path->indices.size() < 2) {
        return canvas;
    }
    auto parentPath = *path;
    parentPath.indices.pop_back();
    const auto* parent = model::controlAt(project, parentPath);
    const auto placement =
        parent != nullptr ? model::placementOf(project.pages[path->page], variant.id, parent->id)
                          : std::nullopt;
    return placement ? registry::SizeRule{placement->width, placement->height} : canvas;
}

model::Placement movedPlacement(model::Placement start, Point delta, const model::GridSpec& grid,
                                registry::SizeRule container) {
    auto x = start.x + static_cast<std::int32_t>(std::lround(delta.x));
    auto y = start.y + static_cast<std::int32_t>(std::lround(delta.y));
    if (grid.snap) {
        x = layout::snapToGrid(x, grid.size);
        y = layout::snapToGrid(y, grid.size);
    }
    start.x = clampAxis(x, start.width, container.width);
    start.y = clampAxis(y, start.height, container.height);
    return start;
}

model::Placement resizedPlacement(model::Placement start, Handle handle, Point delta,
                                  const model::GridSpec& grid, registry::SizeRule container,
                                  registry::SizeRule minimum) {
    const bool left =
        handle == Handle::topLeft || handle == Handle::left || handle == Handle::bottomLeft;
    const bool right =
        handle == Handle::topRight || handle == Handle::right || handle == Handle::bottomRight;
    const bool top =
        handle == Handle::topLeft || handle == Handle::top || handle == Handle::topRight;
    const bool bottom =
        handle == Handle::bottomLeft || handle == Handle::bottom || handle == Handle::bottomRight;
    const auto dx = static_cast<std::int32_t>(std::lround(delta.x));
    const auto dy = static_cast<std::int32_t>(std::lround(delta.y));
    const auto snap = [&](std::int32_t v) {
        return grid.snap ? layout::snapToGrid(v, grid.size) : v;
    };
    // Each dragged edge: follow, snap, clamp to the container, keep the minimum to the opposite
    // edge (a clamp wins over a snap, UX-SNAP-05).
    std::int32_t l = start.x;
    std::int32_t t = start.y;
    std::int32_t r = start.x + start.width;
    std::int32_t b = start.y + start.height;
    if (left) {
        l = std::min(std::max(snap(l + dx), 0), r - minimum.width);
    }
    if (right) {
        r = std::max(std::min(snap(r + dx), container.width), l + minimum.width);
    }
    if (top) {
        t = std::min(std::max(snap(t + dy), 0), b - minimum.height);
    }
    if (bottom) {
        b = std::max(std::min(snap(b + dy), container.height), t + minimum.height);
    }
    return model::Placement{l, t, r - l, b - t};
}

model::Placement freePlacement(const model::Page& page, const model::LayoutVariant& variant,
                               registry::SizeRule size) {
    std::vector<Rect> taken;
    for (const auto& c : page.controls) {
        if (const auto p = model::placementOf(page, variant.id, c.id)) {
            taken.push_back(Rect{static_cast<float>(p->x), static_cast<float>(p->y),
                                 static_cast<float>(p->width), static_cast<float>(p->height)});
        }
    }
    const std::int32_t step = variant.grid.size > 0 ? variant.grid.size : 8;
    // ponytail: brute-force scan, O(cells x controls); fine for a few hundred controls.
    for (std::int32_t y = 0; y + size.height <= variant.canvasHeight; y += step) {
        for (std::int32_t x = 0; x + size.width <= variant.canvasWidth; x += step) {
            const Rect candidate{static_cast<float>(x), static_cast<float>(y),
                                 static_cast<float>(size.width), static_cast<float>(size.height)};
            if (std::none_of(taken.begin(), taken.end(),
                             [&](const Rect& r) { return r.intersects(candidate); })) {
                return model::Placement{x, y, size.width, size.height};
            }
        }
    }
    return model::Placement{std::max(0, (variant.canvasWidth - size.width) / 2),
                            std::max(0, (variant.canvasHeight - size.height) / 2), size.width,
                            size.height};
}

std::vector<Field> inspectorFields(const model::Project& project, const model::ControlId& control,
                                   const registry::ControlTypeRegistry& types,
                                   const design::ResolvedTheme& theme) {
    const auto at = locate(project, control);
    if (at.control == nullptr) {
        return {};
    }
    const auto* type = types.find(at.control->type);
    const auto placement =
        model::placementOf(*at.page, at.variant->id, control).value_or(model::Placement{});
    std::vector<Field> out{
        {"name", "Name", Field::Kind::text, at.control->name, {}},
        {"x", "X", Field::Kind::integer, std::to_string(placement.x), {}},
        {"y", "Y", Field::Kind::integer, std::to_string(placement.y), {}},
        {"width", "W", Field::Kind::integer, std::to_string(placement.width), {}},
        {"height", "H", Field::Kind::integer, std::to_string(placement.height), {}},
    };
    if (type == nullptr) {
        return out;
    }
    for (const auto& d : type->properties) {
        if (d.hidden) {
            continue;
        }
        const bool choice = d.type == registry::PropertyType::enumeration;
        out.push_back({d.key, d.label, kindOf(d.type),
                       toText(registry::effectiveProperty(*type, at.control->props, d.key)),
                       choice ? d.allowedValues : std::vector<std::string>{},
                       choice && d.allowedLabels.size() == d.allowedValues.size()
                           ? d.allowedLabels
                           : std::vector<std::string>{}});
    }
    if (hasColorStyle(*type)) {
        Field colour{"style.color",
                     "Colour",
                     Field::Kind::choice,
                     std::string{kDefaultColour},
                     {std::string{kDefaultColour}}};
        for (auto& slot : theme.paletteSlots()) {
            colour.choices.push_back(std::move(slot));
        }
        if (const auto& c = at.control->style.color) {
            colour.value = c->starts_with("palette.") ? c->substr(8) : *c;
        }
        out.push_back(std::move(colour));
    }
    return out;
}

foundation::Result<std::unique_ptr<editing::EditCommand>>
inspectorCommand(const model::Project& project, const model::ControlId& control,
                 const registry::ControlTypeRegistry& types, std::string_view key,
                 std::string_view value) {
    using Command = std::unique_ptr<editing::EditCommand>;
    const auto at = locate(project, control);
    if (at.control == nullptr) {
        return invalid("E_REF_CONTROL", "no such control");
    }
    if (key == "name") {
        auto name = trimmed(value);
        if (name.empty() || name.size() > 100) {
            return invalid("E_RANGE", "Name must be 1-100 characters", "name");
        }
        return Command{std::make_unique<editing::RenameControlCommand>(control, std::move(name))};
    }
    if (key == "style.color") {
        std::optional<std::string> ref;
        if (value != kDefaultColour && !value.empty()) {
            ref = "palette." + std::string{value};
        }
        return Command{std::make_unique<editing::SetStyleColorCommand>(control, std::move(ref))};
    }
    const auto* type = types.find(at.control->type);
    if (key == "x" || key == "y" || key == "width" || key == "height") {
        const auto n = parseInteger(value);
        if (!n) {
            return invalid("E_TYPE", "Must be a whole number", std::string{key});
        }
        auto p = model::placementOf(*at.page, at.variant->id, control).value_or(model::Placement{});
        const auto v = static_cast<std::int32_t>(std::clamp<std::int64_t>(*n, -100000, 100000));
        (key == "x" ? p.x : key == "y" ? p.y : key == "width" ? p.width : p.height) = v;
        // UX-INSP-04: clamp to the minimum size and into the container.
        const auto container = containerSize(project, *at.variant, control);
        const auto minimum =
            type != nullptr ? minimumSize(*type, *at.control) : registry::SizeRule{1, 1};
        p.width = std::clamp(p.width, minimum.width, std::max(minimum.width, container.width));
        p.height = std::clamp(p.height, minimum.height, std::max(minimum.height, container.height));
        p.x = clampAxis(p.x, p.width, container.width);
        p.y = clampAxis(p.y, p.height, container.height);
        return Command{std::make_unique<editing::ResizeControlCommand>(at.variant->id, control, p)};
    }
    const auto* d = type != nullptr ? registry::descriptor(*type, key) : nullptr;
    if (d == nullptr) {
        return invalid("E_UNKNOWN_KEY", "no such field", std::string{key});
    }
    model::PropertyValue v;
    switch (d->type) {
    case registry::PropertyType::boolean:
        if (value != "true" && value != "false") {
            return invalid("E_TYPE", "Must be true or false", std::string{key});
        }
        v = value == "true";
        break;
    case registry::PropertyType::integer: {
        const auto n = parseInteger(value);
        if (!n) {
            return invalid("E_TYPE", "Must be a whole number", std::string{key});
        }
        v = *n;
        break;
    }
    case registry::PropertyType::number: {
        const auto n = parseNumber(value);
        if (!n) {
            return invalid("E_TYPE", "Must be a number", std::string{key});
        }
        v = *n;
        break;
    }
    case registry::PropertyType::string:
    case registry::PropertyType::enumeration:
        v = std::string{value};
        break;
    }
    return Command{
        std::make_unique<editing::SetPropertyCommand>(control, std::string{key}, std::move(v))};
}

std::vector<Field> projectFields(const model::Project& project, std::size_t page) {
    std::vector<Field> out{{"project.name", "Name", Field::Kind::text, project.meta.name, {}}};
    std::vector<Field> pageOut;
    if (page < project.pages.size()) {
        const auto& bg = project.pages[page].background;
        const bool image = bg.image != nullptr && !bg.image->empty();
        pageOut.push_back(
            {"page.background.color", "Colour", Field::Kind::text, bg.color.value_or(""), {}});
        pageOut.push_back(
            {"page.background.image", "Image", Field::Kind::text, image ? "set" : "", {}});
        if (image) {
            pageOut.push_back({"page.background.fit",
                               "Image fit",
                               Field::Kind::choice,
                               bg.fit == model::BackgroundFit::contain   ? "contain"
                               : bg.fit == model::BackgroundFit::stretch ? "stretch"
                                                                         : "cover",
                               {"cover", "contain", "stretch"}});
            pageOut.push_back({"page.background.dim",
                               "Dim",
                               Field::Kind::integer,
                               std::to_string(std::lround(bg.dim * 100.0)),
                               {}});
        }
    }
    const auto done = [&] {
        out.insert(out.end(), pageOut.begin(), pageOut.end());
        return out;
    };
    if (project.layoutVariants.empty()) {
        return done();
    }
    const auto& v = project.layoutVariants.front();
    out.push_back(
        {"grid.size", "Grid size", Field::Kind::integer, std::to_string(v.grid.size), {}});
    out.push_back(
        {"grid.snap", "Snap to grid", Field::Kind::toggle, v.grid.snap ? "true" : "false", {}});
    out.push_back({"fit",
                   "Canvas fit",
                   Field::Kind::choice,
                   v.fit == model::FitMode::contain ? "contain" : "stretch",
                   {"contain", "stretch"}});
    return done();
}

foundation::Result<std::unique_ptr<editing::EditCommand>>
projectCommand(const model::Project& project, std::size_t page, std::string_view key,
               std::string_view value) {
    if (key == "project.name") {
        return std::unique_ptr<editing::EditCommand>(
            std::make_unique<editing::RenameProjectCommand>(trimmed(value)));
    }
    if (key.starts_with("page.background.")) {
        if (page >= project.pages.size()) {
            return invalid("E_REF_PAGE", "no current page", std::string{key});
        }
        auto bg = project.pages[page].background;
        const auto text = trimmed(value);
        if (key == "page.background.color") {
            bg.color = text.empty() ? std::nullopt : std::optional<std::string>(text);
        } else if (key == "page.background.image") {
            bg.image = value.empty() ? nullptr : std::make_shared<const std::string>(value);
        } else if (key == "page.background.fit") {
            if (text != "cover" && text != "contain" && text != "stretch") {
                return invalid("E_ENUM", "Must be cover, contain or stretch", std::string{key});
            }
            bg.fit = text == "contain"   ? model::BackgroundFit::contain
                     : text == "stretch" ? model::BackgroundFit::stretch
                                         : model::BackgroundFit::cover;
        } else if (key == "page.background.dim") {
            const auto percent = parseRowInteger(value, key);
            if (!percent.ok()) {
                return percent.error();
            }
            if (percent.value() < 0 || percent.value() > 100) {
                return invalid("E_RANGE", "Dim is 0 to 100", std::string{key});
            }
            bg.dim = static_cast<double>(percent.value()) / 100.0;
        } else {
            return invalid("E_UNKNOWN_KEY", "unknown page field", std::string{key});
        }
        return std::unique_ptr<editing::EditCommand>(
            std::make_unique<editing::SetPageBackgroundCommand>(project.pages[page].id,
                                                                std::move(bg)));
    }
    if (project.layoutVariants.empty()) {
        return invalid("E_UNKNOWN_KEY", "project has no layout variant", std::string{key});
    }
    const auto& v = project.layoutVariants.front();
    auto grid = v.grid;
    if (key == "grid.size") {
        const auto size = parseRowInteger(value, key);
        if (!size.ok()) {
            return size.error();
        }
        grid.size = size.value();
    } else if (key == "grid.snap") {
        const auto text = trimmed(value);
        if (text != "true" && text != "false") {
            return invalid("E_TYPE", "Must be true or false", std::string{key});
        }
        grid.snap = text == "true";
    } else if (key == "fit") {
        const auto text = trimmed(value);
        if (text != "contain" && text != "stretch") {
            return invalid("E_ENUM", "Must be contain or stretch", std::string{key});
        }
        return std::unique_ptr<editing::EditCommand>(std::make_unique<editing::SetFitCommand>(
            v.id, text == "contain" ? model::FitMode::contain : model::FitMode::stretch));
    } else {
        return invalid("E_UNKNOWN_KEY", "unknown project field", std::string{key});
    }
    return std::unique_ptr<editing::EditCommand>(
        std::make_unique<editing::SetGridCommand>(v.id, grid));
}

std::string newPageName(const model::Project& project) {
    for (std::size_t n = 1;; ++n) {
        auto name = "Page " + std::to_string(n);
        if (std::none_of(project.pages.begin(), project.pages.end(),
                         [&](const model::Page& p) { return p.name == name; })) {
            return name;
        }
    }
}

Row toRow(const model::Binding& binding) {
    Row row;
    row.source = binding.source;
    row.direction = binding.direction;
    std::optional<std::uint8_t> channel;
    std::visit(
        [&](const auto& m) {
            using T = std::decay_t<decltype(m)>;
            channel = m.channel;
            if constexpr (std::is_same_v<T, model::NoteSpec>) {
                row.type = "note";
                row.number = m.note ? int{*m.note} : -1;
                row.notes = !m.note;
            } else if constexpr (std::is_same_v<T, model::CcSpec>) {
                row.type = "cc";
                row.number = m.controller;
            } else if constexpr (std::is_same_v<T, model::ProgramChangeSpec>) {
                row.type = "programChange";
                row.number = m.program ? int{*m.program} : -1;
            } else if constexpr (std::is_same_v<T, model::PitchBendSpec>) {
                row.type = "pitchBend";
            } else {
                row.type = "channelPressure";
            }
        },
        binding.message);
    row.channel = channel ? int{*channel} : 0;
    row.rangeMax = row.type == "pitchBend" ? 16383 : 127;
    if (binding.range) {
        row.rangeMin = binding.range->min;
        row.rangeMax = binding.range->max;
    }
    return row;
}

foundation::Result<int> parseRowInteger(std::string_view text, std::string_view field,
                                        std::optional<int> empty) {
    if (empty && trimmed(text).empty()) {
        return *empty;
    }
    const auto n = parseInteger(text);
    if (!n || *n < std::numeric_limits<int>::min() || *n > std::numeric_limits<int>::max()) {
        return invalid("E_TYPE", "Must be a whole number", std::string{field});
    }
    return static_cast<int>(*n);
}

foundation::Result<model::Binding> fromRow(const Row& row, model::BindingId id) {
    if (row.channel < 0 || row.channel > 16) {
        return invalid("E_RANGE", "Channel must be 1-16", "channel");
    }
    const std::optional<std::uint8_t> channel =
        row.channel == 0 ? std::nullopt
                         : std::optional<std::uint8_t>(static_cast<std::uint8_t>(row.channel));
    const bool numberValid = row.number >= 0 && row.number <= 127;
    model::Binding b;
    b.id = std::move(id);
    b.source = row.source;
    b.direction = row.direction;
    if (row.notes) {
        b.message = model::NoteSpec{channel, std::nullopt};  // DATA_MODEL.md §5.2
    } else if (row.type == "note" || row.type == "cc") {
        if (!numberValid) {
            return invalid("E_RANGE", "Must be 0-127", "number");
        }
        const auto n = static_cast<std::uint8_t>(row.number);
        if (row.type == "note") {
            b.message = model::NoteSpec{channel, n};
        } else {
            b.message = model::CcSpec{channel, n};
        }
    } else if (row.type == "programChange") {
        if (row.number != -1 && !numberValid) {
            return invalid("E_RANGE", "Must be 0-127", "number");
        }
        std::optional<std::uint8_t> program;
        if (row.number != -1) {
            program = static_cast<std::uint8_t>(row.number);
            b.direction = model::Direction::out;  // an event message is output only (UX-BIND-05)
        }
        b.message = model::ProgramChangeSpec{channel, program};
    } else if (row.type == "pitchBend") {
        b.message = model::PitchBendSpec{channel};
    } else if (row.type == "channelPressure") {
        b.message = model::ChannelPressureSpec{channel};
    } else {
        return invalid("E_MESSAGE_TYPE", "unknown message type", "type");
    }
    const int full = row.type == "pitchBend" ? 16383 : 127;
    if (row.rangeMin < 0 || row.rangeMin > full || row.rangeMax < 0 || row.rangeMax > full) {
        return invalid("E_RANGE_RESOLUTION", "Range must be 0-" + std::to_string(full), "range");
    }
    if (model::valueKind(b) != model::BindingValueKind::event &&
        (row.rangeMin != 0 || row.rangeMax != full)) {
        b.range = model::RawRange{static_cast<std::uint16_t>(row.rangeMin),
                                  static_cast<std::uint16_t>(row.rangeMax)};
    }
    return b;
}

model::Binding newBinding(const model::Project& project, const model::Control& control,
                          const registry::ControlTypeDefinition& type) {
    const auto defaultChannel = project.defaults.channel;
    std::set<int> controllers;
    std::set<int> notes;
    for (const auto& page : project.pages) {
        for (const auto* c : model::controlsInDrawOrder(page)) {
            for (const auto& b : c->bindings) {
                if (const auto* cc = std::get_if<model::CcSpec>(&b.message);
                    cc != nullptr && cc->channel.value_or(defaultChannel) == defaultChannel) {
                    controllers.insert(cc->controller);
                } else if (const auto* n = std::get_if<model::NoteSpec>(&b.message);
                           n != nullptr && n->note &&
                           n->channel.value_or(defaultChannel) == defaultChannel) {
                    notes.insert(*n->note);
                }
            }
        }
    }
    std::set<std::string> ids;
    for (const auto& b : control.bindings) {
        ids.insert(b.id.value());
    }
    int index = 1;
    while (ids.contains("b" + std::to_string(index))) {
        ++index;
    }
    model::Binding b;
    b.id = model::BindingId{"b" + std::to_string(index)};
    b.source = type.channels.empty() ? std::string{"value"} : type.channels.front().name;
    b.direction = type.touch ? model::Direction::inout : model::Direction::in;
    if (!type.channels.empty() && type.channels.front().kind == registry::ChannelKind::noteEvents) {
        b.message = model::NoteSpec{std::nullopt, std::nullopt};  // keyboard form, default channel
    } else if (type.id == "drumPad") {
        int note = 36;
        while (notes.contains(note) && note < 127) {
            ++note;
        }
        b.message = model::NoteSpec{std::nullopt, static_cast<std::uint8_t>(note)};
    } else {
        int cc = 1;
        while (controllers.contains(cc) && cc <= 119) {
            ++cc;
        }
        b.message = model::CcSpec{std::nullopt, static_cast<std::uint8_t>(cc > 119 ? 1 : cc)};
    }
    return b;
}

}  // namespace ms::presentation::editor
