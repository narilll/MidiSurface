#include "ms/registry/ControlTypeRegistry.h"

#include <algorithm>
#include <cmath>

namespace ms::registry {

namespace {

using foundation::IssueSeverity;
using foundation::ValidationIssue;

void error(std::vector<ValidationIssue>& out, std::string code, std::string path,
           std::string message) {
    out.push_back({IssueSeverity::error, std::move(code), std::move(path), std::move(message)});
}

void checkProp(const PropertyDescriptor& d, const model::PropertyValue& v, const std::string& path,
               std::vector<ValidationIssue>& out) {
    const auto* b = std::get_if<bool>(&v);
    const auto* i = std::get_if<std::int64_t>(&v);
    const auto* n = std::get_if<double>(&v);
    const auto* s = std::get_if<std::string>(&v);
    double number = 0;
    switch (d.type) {
    case PropertyType::boolean:
        if (b == nullptr) {
            error(out, "E_TYPE", path, "boolean expected");
        }
        return;
    case PropertyType::integer:
        if (i != nullptr) {
            number = static_cast<double>(*i);
        } else if (n != nullptr && std::floor(*n) == *n) {  // 7.0 is an integer (DATA_MODEL §1)
            number = *n;
        } else {
            error(out, "E_TYPE", path, "integer expected");
            return;
        }
        break;
    case PropertyType::number:
        if (i != nullptr) {
            number = static_cast<double>(*i);
        } else if (n != nullptr) {
            number = *n;
        } else {
            error(out, "E_TYPE", path, "number expected");
            return;
        }
        break;
    case PropertyType::string:
        if (s == nullptr) {
            error(out, "E_TYPE", path, "string expected");
        } else if (d.maxLength != 0 && s->size() > d.maxLength) {
            error(out, "E_LENGTH", path, "string too long");
        }
        return;
    case PropertyType::enumeration:
        if (s == nullptr) {
            error(out, "E_TYPE", path, "string expected");
        } else if (std::find(d.allowedValues.begin(), d.allowedValues.end(), *s) ==
                   d.allowedValues.end()) {
            error(out, "E_ENUM", path, "value not allowed");
        }
        return;
    }
    if ((d.min != 0 || d.max != 0) && (number < d.min || number > d.max)) {
        error(out, "E_RANGE", path, "number outside its range");
    }
}

void checkStyle(const ControlTypeDefinition& type, const model::Style& st, const std::string& path,
                std::vector<ValidationIssue>& out) {
    const auto check = [&](bool present, const char* key) {
        if (present &&
            std::find(type.styleKeys.begin(), type.styleKeys.end(), key) == type.styleKeys.end()) {
            error(out, "E_UNKNOWN_KEY", path + "/" + key, "style key not declared by the type");
        }
    };
    check(st.color.has_value(), "color");
    check(st.showValue.has_value(), "showValue");
    check(st.font.has_value(), "font");
    check(st.icon.has_value(), "icon");
    check(st.variant.has_value(), "variant");
    check(st.fillOrigin.has_value(), "fillOrigin");
    check(st.align.has_value(), "align");
    check(st.colorMode.has_value(), "colorMode");
    check(st.dimmable.has_value(), "dimmable");
    if (st.color && !st.color->starts_with("palette.")) {
        error(out, "E_PATTERN", path + "/color", "colour must be a palette reference");
    }
}

void checkControl(const model::Control& c, const std::string& path,
                  const ControlTypeRegistry& types, std::vector<ValidationIssue>& out) {
    const ControlTypeDefinition* type = types.find(c.type);
    if (type == nullptr) {
        error(out, "E_TYPE_NOT_SUPPORTED", path + "/type", "control type not registered");
    } else {
        for (const auto& [key, value] : c.props.entries) {
            const std::string ppath = path + "/props/" + key;
            if (const auto* d = descriptor(*type, key)) {
                checkProp(*d, value, ppath, out);
            } else {
                error(out, "E_UNKNOWN_KEY", ppath, "property not declared by the type");
            }
        }
        checkStyle(*type, c.style, path + "/style", out);
        if (!c.bindings.empty() && type->channels.empty()) {
            error(out, "E_UNKNOWN_KEY", path + "/bindings", "type has no value channels");
        }
        if (type->constraints != nullptr) {
            type->constraints(c, path, out);
        }
        for (std::size_t b = 0; b < c.bindings.size(); ++b) {
            const auto& binding = c.bindings[b];
            const auto source =
                std::find_if(type->channels.begin(), type->channels.end(),
                             [&](const auto& ch) { return ch.name == binding.source; });
            const std::string bpath = path + "/bindings/" + std::to_string(b);
            if (source == type->channels.end()) {
                if (!type->channels.empty()) {
                    error(out, "E_SOURCE_UNKNOWN", bpath + "/source",
                          "source is not a value channel of the type");
                }
                continue;
            }
            // DATA_MODEL.md §5.3: noteEvents sources take the keyboard form only, others never.
            const bool stream = model::valueKind(binding) == model::BindingValueKind::noteStream;
            if (stream != (source->kind == ChannelKind::noteEvents)) {
                error(out, "E_MESSAGE_INCOMPATIBLE", bpath + "/message",
                      stream ? "a note without a note number needs a keyboard source"
                             : "this source takes only a note without a note number");
            }
        }
        if (!c.children.empty() && !type->container) {
            error(out, "E_UNKNOWN_KEY", path + "/children", "type is not a container");
        }
    }
    for (std::size_t i = 0; i < c.children.size(); ++i) {
        checkControl(c.children[i], path + "/children/" + std::to_string(i), types, out);
    }
}

}  // namespace

std::vector<foundation::ValidationIssue> validate(const model::Project& project,
                                                  const ControlTypeRegistry& types) {
    std::vector<ValidationIssue> out;
    for (std::size_t p = 0; p < project.pages.size(); ++p) {
        const auto& controls = project.pages[p].controls;
        for (std::size_t i = 0; i < controls.size(); ++i) {
            checkControl(controls[i],
                         "/pages/" + std::to_string(p) + "/controls/" + std::to_string(i), types,
                         out);
        }
    }
    return out;
}

}  // namespace ms::registry
