#pragma once

#include "ms/foundation/Error.h"
#include "ms/foundation/Result.h"
#include "ms/model/Project.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace ms::registry {

// Control type definitions (ARCHITECTURE.md §5.5, DATA_MODEL.md §4), fast-track form. Filled once
// at start-up by controls::registerBuiltinControls, then read-only. Thread: main while filling,
// any once filled.

// noteEvents: no stored value; the control sends and receives note on/off per key
// (DATA_MODEL.md §2.1). Its bindings use the keyboard binding form (§5.2).
enum class ChannelKind : std::uint8_t { continuous, binary, gate, noteEvents };

struct ValueChannelDecl {
    std::string name;  // "value", "x", "y"
    ChannelKind kind = ChannelKind::continuous;
    bool inScene = true;  // false: Engine::snapshot leaves the channel out (sceneMorph crossfader)
    friend bool operator==(const ValueChannelDecl&, const ValueChannelDecl&) = default;
};

enum class PropertyType : std::uint8_t { boolean, integer, number, string, enumeration };

struct PropertyDescriptor {
    std::string key;
    std::string label;
    PropertyType type = PropertyType::number;
    model::PropertyValue defaultValue;
    double min = 0;                          // integer and number only
    double max = 0;                          // integer and number only; min == max == 0: no range
    std::size_t maxLength = 0;               // string only; 0: no limit
    std::vector<std::string> allowedValues;  // enumeration only
    // enumeration only; parallel to allowedValues, or empty: the ids are shown
    std::vector<std::string> allowedLabels{};
    bool hidden = false;  // not offered by the inspector (set by the app itself)
    friend bool operator==(const PropertyDescriptor&, const PropertyDescriptor&) = default;
};

struct SizeRule {  // canvas pt
    std::int32_t width = 0;
    std::int32_t height = 0;
    friend bool operator==(const SizeRule&, const SizeRule&) = default;
};

// Rules relating one control's keys to each other (E_PROP_CONSTRAINT), appended to `out`.
using ConstraintCheck = void (*)(const model::Control& control, const std::string& path,
                                 std::vector<foundation::ValidationIssue>& out);

struct ControlTypeDefinition {
    std::string id;  // "knob"
    std::string displayName;
    std::vector<ValueChannelDecl> channels;  // declaration order = channel order
    std::vector<PropertyDescriptor> properties;
    std::vector<std::string> styleKeys;  // allowed `style` keys, e.g. "color", "showValue", "font"
    SizeRule defaultSize;
    SizeRule minimumSize;
    bool touch = false;      // receives pointer input
    bool container = false;  // may have children
    ConstraintCheck constraints = nullptr;
    friend bool operator==(const ControlTypeDefinition&, const ControlTypeDefinition&) = default;
};

class ControlTypeRegistry {
public:
    // Thread: main. Duplicate id: Error{validation, "registry.duplicate_type"}. Adding invalidates
    // pointers returned by find(); register everything before the first lookup.
    [[nodiscard]] foundation::Result<void> add(ControlTypeDefinition definition) {
        if (find(definition.id) != nullptr) {
            return foundation::Error{foundation::ErrorCategory::validation,
                                     "registry.duplicate_type",
                                     "control type '" + definition.id + "' is already registered",
                                     "",
                                     {}};
        }
        definitions_.push_back(std::move(definition));
        return {};
    }
    // nullptr when not registered.
    [[nodiscard]] const ControlTypeDefinition* find(std::string_view id) const {
        for (const auto& d : definitions_) {
            if (d.id == id) {
                return &d;
            }
        }
        return nullptr;
    }
    // Registration order = palette order.
    [[nodiscard]] const std::vector<ControlTypeDefinition>& all() const { return definitions_; }

private:
    std::vector<ControlTypeDefinition> definitions_;
};

// nullptr when the type has no such property.
[[nodiscard]] inline const PropertyDescriptor* descriptor(const ControlTypeDefinition& type,
                                                          std::string_view key) {
    for (const auto& d : type.properties) {
        if (d.key == key) {
            return &d;
        }
    }
    return nullptr;
}

// The bag's value, else the descriptor's default, else false.
[[nodiscard]] inline model::PropertyValue effectiveProperty(const ControlTypeDefinition& type,
                                                            const model::PropertyBag& props,
                                                            std::string_view key) {
    if (const auto* v = props.find(key)) {
        return *v;
    }
    if (const auto* d = descriptor(type, key)) {
        return d->defaultValue;
    }
    return false;
}

// Integer or number as double; anything else 0.
[[nodiscard]] inline double effectiveNumber(const ControlTypeDefinition& type,
                                            const model::PropertyBag& props, std::string_view key) {
    const auto v = effectiveProperty(type, props, key);
    if (const auto* i = std::get_if<std::int64_t>(&v)) {
        return static_cast<double>(*i);
    }
    if (const auto* d = std::get_if<double>(&v)) {
        return *d;
    }
    return 0;
}

// Boolean; anything else false.
[[nodiscard]] inline bool effectiveBool(const ControlTypeDefinition& type,
                                        const model::PropertyBag& props, std::string_view key) {
    const auto v = effectiveProperty(type, props, key);
    const auto* b = std::get_if<bool>(&v);
    return b != nullptr && *b;
}

// String (also enumeration); anything else "".
[[nodiscard]] inline std::string effectiveString(const ControlTypeDefinition& type,
                                                 const model::PropertyBag& props,
                                                 std::string_view key) {
    auto v = effectiveProperty(type, props, key);
    if (auto* s = std::get_if<std::string>(&v)) {
        return std::move(*s);
    }
    return {};
}

// Every per-type rule (stage 2b, WP-03): type registered (E_TYPE_NOT_SUPPORTED), props against the
// descriptors (E_UNKNOWN_KEY, E_TYPE, E_ENUM, E_RANGE), the type's constraints (E_PROP_CONSTRAINT),
// binding source exists (E_SOURCE_UNKNOWN), the keyboard binding form exactly on noteEvents
// sources (E_MESSAGE_INCOMPATIBLE), bindings only on types with channels, children only on
// containers. Thread: any.
[[nodiscard]] std::vector<foundation::ValidationIssue> validate(const model::Project& project,
                                                                const ControlTypeRegistry& types);

}  // namespace ms::registry
