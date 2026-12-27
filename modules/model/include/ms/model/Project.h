#pragma once

#include "ms/foundation/Id.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace ms::model {

// The project document (DATA_MODEL.md), fast-track form: plain aggregates with std::vector, checked
// by validateProject (Operations.h) instead of per-type factories. Immutable by convention: edits
// build a new Project (ADR-04). Thread: any (values).

struct ProjectTag;
struct PageTag;
struct ControlTag;
struct BindingTag;
struct LogicalPortTag;
struct LayoutVariantTag;
using ProjectId = foundation::Id<ProjectTag>;
using PageId = foundation::Id<PageTag>;
using ControlId = foundation::Id<ControlTag>;
using BindingId = foundation::Id<BindingTag>;
using LogicalPortId = foundation::Id<LogicalPortTag>;
using LayoutVariantId = foundation::Id<LayoutVariantTag>;

// JSON boolean, integer, number or string of a `props` entry.
using PropertyValue = std::variant<bool, std::int64_t, double, std::string>;

struct PropertyBag {
    std::vector<std::pair<std::string, PropertyValue>> entries;  // file order

    [[nodiscard]] const PropertyValue* find(std::string_view key) const {
        for (const auto& [k, v] : entries) {
            if (k == key) {
                return &v;
            }
        }
        return nullptr;
    }
    // Replaces the value of `key`, or appends it.
    [[nodiscard]] PropertyBag with(std::string key, PropertyValue v) const {
        PropertyBag copy = *this;
        for (auto& [k, existing] : copy.entries) {
            if (k == key) {
                existing = std::move(v);
                return copy;
            }
        }
        copy.entries.emplace_back(std::move(key), std::move(v));
        return copy;
    }

    friend bool operator==(const PropertyBag&, const PropertyBag&) = default;
};

struct FontStyle {  // token names
    std::optional<std::string> size;
    std::optional<std::string> weight;
    std::optional<std::string> family;
    friend bool operator==(const FontStyle&, const FontStyle&) = default;
};

struct Style {
    std::optional<std::string> color;  // palette token, e.g. "palette.amber"
    std::optional<bool> showValue;
    std::optional<FontStyle> font;
    std::optional<std::string> icon;
    std::optional<std::string> variant;
    std::optional<std::string> fillOrigin;
    std::optional<std::string> align;
    std::optional<std::string> colorMode;
    std::optional<bool> dimmable;
    friend bool operator==(const Style&, const Style&) = default;
};

enum class Direction : std::uint8_t { out, in, inout };

// MIDI channels are 1-16 everywhere; an absent channel means the project's default channel.
struct NoteSpec {
    std::optional<std::uint8_t> channel;
    std::optional<std::uint8_t> note;  // absent only in the keyboard binding form (DATA_MODEL §5.2)
    friend bool operator==(const NoteSpec&, const NoteSpec&) = default;
};
struct CcSpec {
    std::optional<std::uint8_t> channel;
    std::uint8_t controller = 0;
    friend bool operator==(const CcSpec&, const CcSpec&) = default;
};
struct ProgramChangeSpec {
    std::optional<std::uint8_t> channel;
    std::optional<std::uint8_t> program;  // present: fixed program, an event message
    friend bool operator==(const ProgramChangeSpec&, const ProgramChangeSpec&) = default;
};
struct PitchBendSpec {
    std::optional<std::uint8_t> channel;
    friend bool operator==(const PitchBendSpec&, const PitchBendSpec&) = default;
};
struct ChannelPressureSpec {
    std::optional<std::uint8_t> channel;
    friend bool operator==(const ChannelPressureSpec&, const ChannelPressureSpec&) = default;
};
// The five MVP message types; the V1 ones are E_MESSAGE_NOT_SUPPORTED in storage.
using BindingTarget =
    std::variant<NoteSpec, CcSpec, ProgramChangeSpec, PitchBendSpec, ChannelPressureSpec>;

struct RawRange {
    std::uint16_t min = 0;
    std::uint16_t max = 0;
    friend bool operator==(const RawRange&, const RawRange&) = default;
};

struct Binding {
    BindingId id;
    std::string source;  // value channel name of the control type, e.g. "value", "x"
    Direction direction = Direction::out;
    BindingTarget message;
    std::optional<RawRange> range;  // absent: the message's full range
    friend bool operator==(const Binding&, const Binding&) = default;
};

// DATA_MODEL.md §5.2, §5.3. noteStream is the keyboard binding form: a note without `note`
// (keyboard and padGrid).
enum class BindingValueKind : std::uint8_t { value, event, noteStream };

[[nodiscard]] inline BindingValueKind valueKind(const Binding& binding) {
    if (const auto* n = std::get_if<NoteSpec>(&binding.message); n != nullptr && !n->note) {
        return BindingValueKind::noteStream;
    }
    if (const auto* pc = std::get_if<ProgramChangeSpec>(&binding.message);
        pc != nullptr && pc->program.has_value()) {
        return BindingValueKind::event;
    }
    return BindingValueKind::value;
}

struct Control {
    ControlId id;
    std::string type;  // control type id, e.g. "knob"
    std::string name;
    PropertyBag props;
    Style style;
    std::vector<Binding> bindings;
    std::vector<Control> children;  // container types only
    friend bool operator==(const Control&, const Control&) = default;
};

struct Placement {  // canvas pt; a child's is relative to its container
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t width = 0;
    std::int32_t height = 0;
    friend bool operator==(const Placement&, const Placement&) = default;
};

struct PageLayout {
    std::vector<std::pair<ControlId, Placement>> placements;
    friend bool operator==(const PageLayout&, const PageLayout&) = default;
};

enum class BackgroundFit : std::uint8_t { cover, contain, stretch };

// Page backdrop (DATA_MODEL §3.5). `color` is "#RRGGBB"; `image` is the base64 of the encoded image
// bytes, never decoded here. The image is shared and immutable so copies of a Project (history,
// scene per frame) stay cheap and the renderer can key its decoded cache on the pointer.
struct PageBackground {
    static constexpr double kDefaultDim = 0.4;
    std::optional<std::string> color;
    std::shared_ptr<const std::string> image;  // null: none
    BackgroundFit fit = BackgroundFit::cover;
    double dim = kDefaultDim;  // 0..1, drawn over the image only

    [[nodiscard]] bool empty() const { return !color && (image == nullptr || image->empty()); }
    friend bool operator==(const PageBackground& a, const PageBackground& b) {
        const bool sameImage = a.image == b.image ||
                               (a.image != nullptr && b.image != nullptr && *a.image == *b.image);
        return a.color == b.color && sameImage && a.fit == b.fit && a.dim == b.dim;
    }
};

struct Page {
    PageId id;
    std::string name;
    std::vector<Control> controls;
    std::vector<std::pair<LayoutVariantId, PageLayout>> layouts;
    PageBackground background;
    friend bool operator==(const Page&, const Page&) = default;
};

enum class FitMode : std::uint8_t { contain, stretch };

struct GridSpec {
    std::int32_t size = 8;
    bool snap = true;
    friend bool operator==(const GridSpec&, const GridSpec&) = default;
};

struct LayoutVariant {
    LayoutVariantId id;
    std::string name;
    std::int32_t canvasWidth = 0;
    std::int32_t canvasHeight = 0;
    FitMode fit = FitMode::contain;
    GridSpec grid;
    friend bool operator==(const LayoutVariant&, const LayoutVariant&) = default;
};

struct LogicalPortDecl {
    LogicalPortId id;
    std::string name;
    friend bool operator==(const LogicalPortDecl&, const LogicalPortDecl&) = default;
};

struct ProjectDefaults {
    LogicalPortId port;
    std::uint8_t channel = 1;
    friend bool operator==(const ProjectDefaults&, const ProjectDefaults&) = default;
};

struct ProjectMeta {
    std::string name;
    std::string description;
    std::string author;
    std::optional<std::string> createdAt;   // ISO 8601
    std::optional<std::string> modifiedAt;  // ISO 8601
    friend bool operator==(const ProjectMeta&, const ProjectMeta&) = default;
};

struct PresetEntry {
    ControlId control;
    std::vector<std::pair<std::string, double>> values;  // channel name → position
    friend bool operator==(const PresetEntry&, const PresetEntry&) = default;
};

struct Preset {  // a scene: written by editing's Store/DeletePresetCommand, recalled by the engine
    std::string id;
    std::string name;
    std::vector<PresetEntry> values;
    friend bool operator==(const Preset&, const Preset&) = default;
};

struct Project {
    ProjectId id;
    ProjectMeta meta;
    std::vector<LogicalPortDecl> ports;
    ProjectDefaults defaults;
    std::string baseTheme = "builtin.dark";
    std::vector<LayoutVariant> layoutVariants;
    std::vector<Page> pages;
    std::vector<Preset> presets;
    friend bool operator==(const Project&, const Project&) = default;
};

}  // namespace ms::model
