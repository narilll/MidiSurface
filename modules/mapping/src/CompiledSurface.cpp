#include "ms/mapping/CompiledSurface.h"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace ms::mapping {

std::uint16_t RangeMapping::toRaw(double v) const {
    v = std::clamp(v, 0.0, 1.0);
    const double a = min;
    const double b = max;
    const double x = a + (v * (b - a));
    const double lo = std::min(a, b);
    const double hi = std::max(a, b);
    return static_cast<std::uint16_t>(std::clamp(std::floor(x + 0.5), lo, hi));
}

double RangeMapping::toNormalised(std::uint16_t raw) const {
    if (min == max) {
        return raw == min ? 1.0 : 0.0;
    }
    const double a = min;
    return std::clamp((static_cast<double>(raw) - a) / (static_cast<double>(max) - a), 0.0, 1.0);
}

std::uint8_t RangeMapping::noteVelocity(double v) const {
    return static_cast<std::uint8_t>(std::clamp<std::uint16_t>(toRaw(v), 1, 127));
}

namespace {

struct Resolved {
    TargetKind kind{};
    std::uint8_t channel{};  // 0 = project default
    std::uint8_t number{};
    RangeMapping range;
};

Resolved resolve(const model::BindingTarget& m) {
    struct V {
        Resolved operator()(const model::NoteSpec& s) const {
            if (!s.note) {
                return {TargetKind::noteStream, s.channel.value_or(0), 0, {0, 127}};
            }
            return {TargetKind::note, s.channel.value_or(0), *s.note, {0, 127}};
        }
        Resolved operator()(const model::CcSpec& s) const {
            return {TargetKind::cc, s.channel.value_or(0), s.controller, {0, 127}};
        }
        Resolved operator()(const model::ProgramChangeSpec& s) const {
            if (s.program) {
                return {TargetKind::programEvent, s.channel.value_or(0), *s.program, {0, 127}};
            }
            return {TargetKind::programValue, s.channel.value_or(0), 0, {0, 127}};
        }
        Resolved operator()(const model::PitchBendSpec& s) const {
            return {TargetKind::pitchBend, s.channel.value_or(0), 0, {0, 16383}};
        }
        Resolved operator()(const model::ChannelPressureSpec& s) const {
            return {TargetKind::channelPressure, s.channel.value_or(0), 0, {0, 127}};
        }
    };
    return std::visit(V{}, m);
}

// Property key for a channel: "invert"/"defaultValue" for "value", "invertX"/"defaultX" for "x".
std::string channelKey(const std::string& base, const std::string& channel) {
    if (channel == "x" || channel == "y") {
        const std::string axis = channel == "x" ? "X" : "Y";
        return (base == "defaultValue" ? std::string("default") : base) + axis;
    }
    return base;
}

foundation::Error fail(std::string code, std::string message) {
    return foundation::Error{
        foundation::ErrorCategory::validation, std::move(code), std::move(message), "", {}};
}

struct Compiler {
    const registry::ControlTypeRegistry& types;
    const model::Project& project;
    CompiledSurface& out;
    std::optional<foundation::Error> error;

    void control(const model::Control& c) {
        const auto* def = types.find(c.type);
        if (def == nullptr) {
            error = fail("E_TYPE_NOT_SUPPORTED", "control type '" + c.type + "' is not registered");
            return;
        }
        const auto first = static_cast<ChannelIndex>(out.channels.size());
        for (const auto& ch : def->channels) {
            ChannelInfo info{c.id, ch.name, ch.kind,
                             registry::effectiveBool(*def, c.props, channelKey("invert", ch.name)),
                             0};
            // `defaultValue` is a channel value (DATA_MODEL.md §4); the channel stores positions.
            info.defaultValue =
                inverse(info, registry::effectiveNumber(*def, c.props,
                                                        channelKey("defaultValue", ch.name)));
            out.channels.push_back(std::move(info));
        }
        for (const auto& b : c.bindings) {
            const auto index = static_cast<BindingIndex>(out.bindings.size());
            out.bindings.push_back({c.id, b.id});
            ChannelIndex channel = first;
            bool found = false;
            for (std::size_t i = 0; i < def->channels.size(); ++i) {
                if (def->channels[i].name == b.source) {
                    channel = first + static_cast<ChannelIndex>(i);
                    found = true;
                }
            }
            if (!found) {
                error = fail("E_SOURCE_UNKNOWN", "binding '" + b.id.value() + "' source '" +
                                                     b.source + "' is not a channel of " + c.type);
                return;
            }
            auto r = resolve(b.message);
            if (const auto& range = b.range; range) {
                r.range = {range->min, range->max};
            }
            const auto midiChannel = r.channel != 0 ? r.channel : project.defaults.channel;
            if (b.direction != model::Direction::in) {
                out.outgoing.push_back({index, channel, project.defaults.port, r.kind, midiChannel,
                                        r.number, r.range});
            }
            if (b.direction != model::Direction::out) {
                out.incoming.push_back({index, channel, project.defaults.port, r.kind, midiChannel,
                                        r.number, r.range});
            }
        }
        for (const auto& child : c.children) {
            if (error) {
                return;
            }
            control(child);
        }
    }
};

}  // namespace

foundation::Result<CompiledSurface> compile(const model::Project& project,
                                            const registry::ControlTypeRegistry& types,
                                            std::uint32_t generation) {
    CompiledSurface out;
    out.generation = generation;
    Compiler c{types, project, out, std::nullopt};
    for (const auto& page : project.pages) {
        for (const auto& control : page.controls) {
            if (c.error) {
                return *c.error;
            }
            c.control(control);
        }
    }
    if (c.error) {
        return *c.error;
    }
    std::stable_sort(out.outgoing.begin(), out.outgoing.end(),
                     [](const auto& a, const auto& b) { return a.channel < b.channel; });
    std::stable_sort(out.incoming.begin(), out.incoming.end(), [](const auto& a, const auto& b) {
        return std::tuple(a.kind, a.midiChannel, a.number) <
               std::tuple(b.kind, b.midiChannel, b.number);
    });
    return out;
}

}  // namespace ms::mapping
