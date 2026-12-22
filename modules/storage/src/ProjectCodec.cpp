#include "ms/storage/ProjectCodec.h"

#include "JsonIo.h"

#include "ms/model/Operations.h"
#include "ms/storage/CodecStages.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <utility>

namespace ms::storage {

namespace {

using J = nlohmann::ordered_json;
using foundation::IssueSeverity;
using foundation::ValidationIssue;

constexpr std::size_t kMaxIssues = 100;
constexpr std::size_t kMaxFileBytes = static_cast<std::size_t>(16U * 1024U * 1024U);
constexpr int kMaxDepth = 8;

// ---------------------------------------------------------------- reading (stages 0 and 1)

struct Ctx {
    std::vector<ValidationIssue> issues;

    void err(std::string code, const std::string& path, std::string message) {
        if (issues.size() < kMaxIssues) {
            issues.push_back({IssueSeverity::error, std::move(code), path, std::move(message)});
        }
    }
};

std::string sub(const std::string& path, std::string_view key) {
    std::string out = path + "/";
    for (const char c : key) {
        if (c == '~') {
            out += "~0";
        } else if (c == '/') {
            out += "~1";
        } else {
            out += c;
        }
    }
    return out;
}
std::string sub(const std::string& path, std::size_t index) {
    return path + "/" + std::to_string(index);
}

std::size_t codePoints(const std::string& s) {
    return static_cast<std::size_t>(std::count_if(s.begin(), s.end(), [](char c) {
        return (static_cast<unsigned char>(c) & 0xC0U) != 0x80U;
    }));
}

bool isId(const std::string& s) {
    return !s.empty() && s.size() <= 64 && std::all_of(s.begin(), s.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
               c == '_' || c == '-';
    });
}

const char* typeName(const J& v) {
    if (v.is_object()) {
        return "an object";
    }
    if (v.is_array()) {
        return "an array";
    }
    if (v.is_string()) {
        return "a string";
    }
    if (v.is_boolean()) {
        return "a boolean";
    }
    if (v.is_null()) {
        return "null";
    }
    return "a number";
}

// Looks up `key`; reports E_REQUIRED when missing and required.
const J* find(Ctx& c, const J& obj, const char* key, const std::string& path, bool required) {
    const auto it = obj.find(key);
    if (it == obj.end()) {
        if (required) {
            c.err("E_REQUIRED", sub(path, key),
                  std::string("required key '") + key + "' is missing");
        }
        return nullptr;
    }
    return &*it;
}

void closed(Ctx& c, const J& obj, const std::string& path,
            std::initializer_list<std::string_view> allowed) {
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        if (std::find(allowed.begin(), allowed.end(), std::string_view(it.key())) ==
            allowed.end()) {
            c.err("E_UNKNOWN_KEY", sub(path, it.key()),
                  "key '" + it.key() + "' is not defined here");
        }
    }
}

// Object-typed member; nullptr (with an issue) when missing/required or of the wrong type.
const J* objectAt(Ctx& c, const J& obj, const char* key, const std::string& path, bool required) {
    const J* v = find(c, obj, key, path, required);
    if (v == nullptr) {
        return nullptr;
    }
    if (!v->is_object()) {
        c.err("E_TYPE", sub(path, key), std::string("expected an object, got ") + typeName(*v));
        return nullptr;
    }
    return v;
}

const J* arrayAt(Ctx& c, const J& obj, const char* key, const std::string& path, bool required,
                 std::size_t lo, std::size_t hi) {
    const J* v = find(c, obj, key, path, required);
    if (v == nullptr) {
        return nullptr;
    }
    if (!v->is_array()) {
        c.err("E_TYPE", sub(path, key), std::string("expected an array, got ") + typeName(*v));
        return nullptr;
    }
    if (v->size() < lo || v->size() > hi) {
        c.err("E_LENGTH", sub(path, key),
              "expected " + std::to_string(lo) + " to " + std::to_string(hi) + " items, got " +
                  std::to_string(v->size()));
    }
    return v;
}

std::optional<std::string> stringAt(Ctx& c, const J& obj, const char* key, const std::string& path,
                                    bool required, std::size_t lo = 0, std::size_t hi = 100) {
    const J* v = find(c, obj, key, path, required);
    if (v == nullptr) {
        return std::nullopt;
    }
    if (!v->is_string()) {
        c.err("E_TYPE", sub(path, key), std::string("expected a string, got ") + typeName(*v));
        return std::nullopt;
    }
    auto s = v->get<std::string>();
    const auto n = codePoints(s);
    if (n < lo || n > hi) {
        c.err("E_LENGTH", sub(path, key),
              "length must be " + std::to_string(lo) + " to " + std::to_string(hi) + ", got " +
                  std::to_string(n));
    }
    return s;
}

std::optional<std::string> idAt(Ctx& c, const J& obj, const char* key, const std::string& path,
                                bool required) {
    auto s = stringAt(c, obj, key, path, required, 0, 1000);
    if (s && !isId(*s)) {
        c.err("E_PATTERN", sub(path, key), "id must match ^[A-Za-z0-9_-]{1,64}$, got '" + *s + "'");
    }
    return s;
}

std::optional<std::string> enumAt(Ctx& c, const J& obj, const char* key, const std::string& path,
                                  bool required, std::initializer_list<std::string_view> allowed) {
    auto s = stringAt(c, obj, key, path, required, 0, 1000);
    if (s && std::find(allowed.begin(), allowed.end(), std::string_view(*s)) == allowed.end()) {
        c.err("E_ENUM", sub(path, key), "'" + *s + "' is not an allowed value");
    }
    return s;
}

std::optional<bool> boolAt(Ctx& c, const J& obj, const char* key, const std::string& path,
                           bool required) {
    const J* v = find(c, obj, key, path, required);
    if (v == nullptr) {
        return std::nullopt;
    }
    if (!v->is_boolean()) {
        c.err("E_TYPE", sub(path, key), std::string("expected a boolean, got ") + typeName(*v));
        return std::nullopt;
    }
    return v->get<bool>();
}

// Integer field: 7 or 7.0 (DATA_MODEL §1); a fraction is E_TYPE.
std::optional<std::int64_t> intValue(Ctx& c, const J& v, const std::string& path, std::int64_t lo,
                                     std::int64_t hi) {
    std::int64_t n = 0;
    if (v.is_number_integer()) {
        n = v.get<std::int64_t>();
    } else if (v.is_number_float() && std::floor(v.get<double>()) == v.get<double>() &&
               std::fabs(v.get<double>()) < 1e15) {
        n = static_cast<std::int64_t>(v.get<double>());
    } else {
        c.err("E_TYPE", path, std::string("expected an integer, got ") + typeName(v));
        return std::nullopt;
    }
    if (n < lo || n > hi) {
        c.err("E_RANGE", path,
              "must be " + std::to_string(lo) + " to " + std::to_string(hi) + ", got " +
                  std::to_string(n));
        return std::nullopt;
    }
    return n;
}

std::optional<std::int64_t> intAt(Ctx& c, const J& obj, const char* key, const std::string& path,
                                  bool required, std::int64_t lo, std::int64_t hi) {
    const J* v = find(c, obj, key, path, required);
    return v == nullptr ? std::nullopt : intValue(c, *v, sub(path, key), lo, hi);
}

// ---- messages and bindings

std::optional<model::BindingTarget> readMessage(Ctx& c, const J& m, const std::string& path) {
    const auto type = stringAt(c, m, "type", path, true, 0, 1000);
    if (!type) {
        return std::nullopt;
    }
    const auto channel = [&]() -> std::optional<std::uint8_t> {
        const auto n = intAt(c, m, "channel", path, false, 1, 16);
        return n ? std::optional<std::uint8_t>(static_cast<std::uint8_t>(*n)) : std::nullopt;
    };
    const auto number7 = [&](const char* key, bool required) -> std::optional<std::uint8_t> {
        const auto n = intAt(c, m, key, path, required, 0, 127);
        return n ? std::optional<std::uint8_t>(static_cast<std::uint8_t>(*n)) : std::nullopt;
    };
    if (*type == "note") {
        closed(c, m, path, {"type", "channel", "note"});
        model::NoteSpec s;
        s.channel = channel();
        s.note = number7("note", false);  // absent: the keyboard binding form (§5.2)
        return s;
    }
    if (*type == "cc") {
        closed(c, m, path, {"type", "channel", "controller"});
        model::CcSpec s;
        s.channel = channel();
        s.controller = number7("controller", true).value_or(0);
        return s;
    }
    if (*type == "programChange") {
        closed(c, m, path, {"type", "channel", "program"});
        model::ProgramChangeSpec s;
        s.channel = channel();
        s.program = number7("program", false);
        return s;
    }
    if (*type == "pitchBend") {
        closed(c, m, path, {"type", "channel"});
        return model::PitchBendSpec{channel()};
    }
    if (*type == "channelPressure") {
        closed(c, m, path, {"type", "channel"});
        return model::ChannelPressureSpec{channel()};
    }
    if (*type == "cc14" || *type == "polyPressure" || *type == "nrpn" || *type == "rpn" ||
        *type == "sysex" || *type == "realtime") {
        c.err("E_MESSAGE_NOT_SUPPORTED", sub(path, "type"),
              "message type '" + *type + "' is not supported in this build");
        return std::nullopt;
    }
    c.err("E_UNKNOWN_MESSAGE_TYPE", sub(path, "type"), "unknown message type '" + *type + "'");
    return std::nullopt;
}

model::Binding readBinding(Ctx& c, const J& b, const std::string& path) {
    model::Binding out;
    closed(c, b, path,
           {"id", "source", "direction", "outputPort", "inputPort", "message", "range", "relative",
            "maxRate"});
    for (const char* key : {"outputPort", "inputPort", "relative", "maxRate"}) {
        if (b.contains(key)) {
            c.err("E_FEATURE_NOT_SUPPORTED", sub(path, key),
                  std::string("'") + key + "' is not supported in this build");
        }
    }
    if (const auto id = idAt(c, b, "id", path, true)) {
        out.id = model::BindingId(*id);
    }
    if (const auto s = stringAt(c, b, "source", path, true, 1, 64)) {
        out.source = *s;
    }
    if (const auto d = enumAt(c, b, "direction", path, true, {"out", "in", "inout"})) {
        out.direction = *d == "in"      ? model::Direction::in
                        : *d == "inout" ? model::Direction::inout
                                        : model::Direction::out;
    }
    if (const J* m = objectAt(c, b, "message", path, true)) {
        if (auto t = readMessage(c, *m, sub(path, "message"))) {
            out.message = *t;
        }
    }
    if (const J* r = objectAt(c, b, "range", path, false)) {
        const auto rp = sub(path, "range");
        closed(c, *r, rp, {"min", "max"});
        const auto lo = intAt(c, *r, "min", rp, true, 0, 16383);
        const auto hi = intAt(c, *r, "max", rp, true, 0, 16383);
        if (lo && hi) {
            out.range =
                model::RawRange{static_cast<std::uint16_t>(*lo), static_cast<std::uint16_t>(*hi)};
        }
    }
    return out;
}

// ---- controls

model::PropertyBag readProps(Ctx& c, const J& p, const std::string& path) {
    model::PropertyBag bag;
    for (auto it = p.begin(); it != p.end(); ++it) {
        const auto& v = it.value();
        const auto vp = sub(path, it.key());
        if (v.is_boolean()) {
            bag.entries.emplace_back(it.key(), v.get<bool>());
        } else if (v.is_number_integer()) {
            bag.entries.emplace_back(it.key(), v.get<std::int64_t>());
        } else if (v.is_number_float()) {
            bag.entries.emplace_back(it.key(), v.get<double>());
        } else if (v.is_string()) {
            bag.entries.emplace_back(it.key(), v.get<std::string>());
        } else {
            c.err("E_TYPE", vp,
                  std::string("a property must be a boolean, number or string, got ") +
                      typeName(v));
        }
    }
    return bag;
}

model::Style readStyle(Ctx& c, const J& s, const std::string& path) {
    model::Style st;
    closed(c, s, path,
           {"color", "showValue", "font", "icon", "variant", "fillOrigin", "align", "colorMode",
            "dimmable"});
    st.color = stringAt(c, s, "color", path, false, 1, 100);
    st.showValue = boolAt(c, s, "showValue", path, false);
    if (const J* f = objectAt(c, s, "font", path, false)) {
        const auto fp = sub(path, "font");
        closed(c, *f, fp, {"size", "weight", "family"});
        model::FontStyle fs;
        fs.size = stringAt(c, *f, "size", fp, false, 1, 100);
        fs.weight = stringAt(c, *f, "weight", fp, false, 1, 100);
        fs.family = stringAt(c, *f, "family", fp, false, 1, 100);
        st.font = fs;
    }
    st.icon = stringAt(c, s, "icon", path, false, 1, 100);
    st.variant = stringAt(c, s, "variant", path, false, 1, 100);
    st.fillOrigin = stringAt(c, s, "fillOrigin", path, false, 1, 100);
    st.align = stringAt(c, s, "align", path, false, 1, 100);
    st.colorMode = stringAt(c, s, "colorMode", path, false, 1, 100);
    st.dimmable = boolAt(c, s, "dimmable", path, false);
    return st;
}

bool isTypeId(const std::string& s) {
    if (s.empty() || s.size() > 32 || s[0] < 'a' || s[0] > 'z') {
        return false;
    }
    return std::all_of(s.begin(), s.end(), [](char ch) {
        return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9');
    });
}

model::Control readControl(Ctx& c, const J& j, const std::string& path, int depth) {
    model::Control out;
    closed(c, j, path, {"id", "type", "name", "props", "style", "bindings", "children"});
    if (const auto id = idAt(c, j, "id", path, true)) {
        out.id = model::ControlId(*id);
    }
    if (const auto t = stringAt(c, j, "type", path, true, 0, 1000)) {
        if (!isTypeId(*t)) {
            c.err("E_PATTERN", sub(path, "type"), "type must match ^[a-z][A-Za-z0-9]{0,31}$");
        }
        out.type = *t;
    }
    if (const auto n = stringAt(c, j, "name", path, true, 1, 100)) {
        out.name = *n;
    }
    if (const J* p = objectAt(c, j, "props", path, false)) {
        out.props = readProps(c, *p, sub(path, "props"));
    }
    if (const J* s = objectAt(c, j, "style", path, false)) {
        out.style = readStyle(c, *s, sub(path, "style"));
    }
    if (const J* bs = arrayAt(c, j, "bindings", path, false, 0, 64)) {
        const auto bp = sub(path, "bindings");
        for (std::size_t i = 0; i < bs->size(); ++i) {
            const J& b = (*bs)[i];
            if (!b.is_object()) {
                c.err("E_TYPE", sub(bp, i), std::string("expected an object, got ") + typeName(b));
                continue;
            }
            out.bindings.push_back(readBinding(c, b, sub(bp, i)));
        }
    }
    if (const J* cs = arrayAt(c, j, "children", path, false, 0, 1000)) {
        const auto cp = sub(path, "children");
        if (depth >= kMaxDepth && !cs->empty()) {
            c.err("E_NESTING_TOO_DEEP", cp, "groups nest at most 8 levels deep");
            return out;
        }
        for (std::size_t i = 0; i < cs->size(); ++i) {
            const J& ch = (*cs)[i];
            if (!ch.is_object()) {
                c.err("E_TYPE", sub(cp, i), std::string("expected an object, got ") + typeName(ch));
                continue;
            }
            out.children.push_back(readControl(c, ch, sub(cp, i), depth + 1));
        }
    }
    return out;
}

// ---- pages, layouts, presets

model::PageLayout readPageLayout(Ctx& c, const J& l, const std::string& path) {
    model::PageLayout out;
    closed(c, l, path, {"placements"});
    const J* ps = objectAt(c, l, "placements", path, true);
    if (ps == nullptr) {
        return out;
    }
    const auto pp = sub(path, "placements");
    for (auto it = ps->begin(); it != ps->end(); ++it) {
        const auto ip = sub(pp, it.key());
        if (!it.value().is_object()) {
            c.err("E_TYPE", ip, std::string("expected an object, got ") + typeName(it.value()));
            continue;
        }
        closed(c, it.value(), ip, {"x", "y", "width", "height"});
        model::Placement pl;
        pl.x = static_cast<std::int32_t>(intAt(c, it.value(), "x", ip, true, 0, 16384).value_or(0));
        pl.y = static_cast<std::int32_t>(intAt(c, it.value(), "y", ip, true, 0, 16384).value_or(0));
        pl.width = static_cast<std::int32_t>(
            intAt(c, it.value(), "width", ip, true, 1, 16384).value_or(0));
        pl.height = static_cast<std::int32_t>(
            intAt(c, it.value(), "height", ip, true, 1, 16384).value_or(0));
        out.placements.emplace_back(model::ControlId(it.key()), pl);
    }
    return out;
}

// Standard base64 (RFC 4648, padded); the model keeps the string undecoded.
bool isBase64(const std::string& s) {
    if (s.size() % 4 != 0) {
        return false;
    }
    std::size_t pad = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        const char ch = s[i];
        if (ch == '=') {
            ++pad;
        } else if (pad > 0 ||
                   !(std::isalnum(static_cast<unsigned char>(ch)) != 0 || ch == '+' || ch == '/')) {
            return false;
        }
    }
    return pad <= 2;
}

constexpr std::size_t kMaxBackgroundImage = 8U * 1024U * 1024U;  // base64 characters

model::PageBackground readBackground(Ctx& c, const J& j, const std::string& path) {
    model::PageBackground out;
    closed(c, j, path, {"color", "image", "fit", "dim"});
    if (const auto col = stringAt(c, j, "color", path, false, 7, 7)) {
        const bool hex = (*col)[0] == '#' &&
                         std::all_of(col->begin() + 1, col->end(),
                                     [](unsigned char ch) { return std::isxdigit(ch) != 0; });
        if (!hex) {
            c.err("E_PATTERN", sub(path, "color"), "colour must match ^#[0-9A-Fa-f]{6}$");
        }
        out.color = *col;
    }
    if (const auto img = stringAt(c, j, "image", path, false, 4, kMaxBackgroundImage)) {
        if (!isBase64(*img)) {
            c.err("E_PATTERN", sub(path, "image"), "image must be base64");
        }
        out.image = std::make_shared<const std::string>(*img);
    }
    if (const auto f = enumAt(c, j, "fit", path, false, {"cover", "contain", "stretch"})) {
        out.fit = *f == "contain"   ? model::BackgroundFit::contain
                  : *f == "stretch" ? model::BackgroundFit::stretch
                                    : model::BackgroundFit::cover;
    }
    if (const J* d = find(c, j, "dim", path, false)) {
        if (!d->is_number()) {
            c.err("E_TYPE", sub(path, "dim"),
                  std::string("expected a number, got ") + typeName(*d));
        } else if (d->get<double>() < 0.0 || d->get<double>() > 1.0) {
            c.err("E_RANGE", sub(path, "dim"), "must be 0 to 1");
        } else {
            out.dim = d->get<double>();
        }
    }
    return out;
}

model::Page readPage(Ctx& c, const J& j, const std::string& path) {
    model::Page out;
    closed(c, j, path, {"id", "name", "controls", "layouts", "background"});
    if (const auto id = idAt(c, j, "id", path, true)) {
        out.id = model::PageId(*id);
    }
    if (const auto n = stringAt(c, j, "name", path, true, 1, 64)) {
        out.name = *n;
    }
    if (const J* cs = arrayAt(c, j, "controls", path, true, 0, 1000)) {
        const auto cp = sub(path, "controls");
        for (std::size_t i = 0; i < cs->size(); ++i) {
            const J& ch = (*cs)[i];
            if (!ch.is_object()) {
                c.err("E_TYPE", sub(cp, i), std::string("expected an object, got ") + typeName(ch));
                continue;
            }
            out.controls.push_back(readControl(c, ch, sub(cp, i), 1));
        }
    }
    if (const J* ls = objectAt(c, j, "layouts", path, true)) {
        const auto lp = sub(path, "layouts");
        for (auto it = ls->begin(); it != ls->end(); ++it) {
            if (!it.value().is_object()) {
                c.err("E_TYPE", sub(lp, it.key()),
                      std::string("expected an object, got ") + typeName(it.value()));
                continue;
            }
            out.layouts.emplace_back(model::LayoutVariantId(it.key()),
                                     readPageLayout(c, it.value(), sub(lp, it.key())));
        }
    }
    if (const J* b = objectAt(c, j, "background", path, false)) {
        out.background = readBackground(c, *b, sub(path, "background"));
    }
    return out;
}

model::LayoutVariant readVariant(Ctx& c, const J& j, const std::string& path) {
    model::LayoutVariant out;
    closed(c, j, path, {"id", "name", "canvas", "fit", "grid", "match"});
    if (j.contains("match")) {
        c.err("E_FEATURE_NOT_SUPPORTED", sub(path, "match"),
              "'match' is not supported in this build");
    }
    if (const auto id = idAt(c, j, "id", path, true)) {
        out.id = model::LayoutVariantId(*id);
    }
    if (const auto n = stringAt(c, j, "name", path, true, 1, 100)) {
        out.name = *n;
    }
    if (const J* cv = objectAt(c, j, "canvas", path, true)) {
        const auto cp = sub(path, "canvas");
        closed(c, *cv, cp, {"width", "height"});
        out.canvasWidth =
            static_cast<std::int32_t>(intAt(c, *cv, "width", cp, true, 64, 16384).value_or(0));
        out.canvasHeight =
            static_cast<std::int32_t>(intAt(c, *cv, "height", cp, true, 64, 16384).value_or(0));
    }
    if (const auto f = enumAt(c, j, "fit", path, false, {"contain", "stretch"})) {
        out.fit = *f == "stretch" ? model::FitMode::stretch : model::FitMode::contain;
    }
    if (const J* g = objectAt(c, j, "grid", path, false)) {
        const auto gp = sub(path, "grid");
        closed(c, *g, gp, {"size", "snap"});
        const J* sz = find(c, *g, "size", gp, true);
        if (sz != nullptr) {
            if (const auto n = intValue(c, *sz, sub(gp, "size"), 0, 100000)) {
                if (*n != 4 && *n != 8 && *n != 16 && *n != 24) {
                    c.err("E_ENUM", sub(gp, "size"), "grid size must be 4, 8, 16 or 24");
                } else {
                    out.grid.size = static_cast<std::int32_t>(*n);
                }
            }
        }
        if (const auto sn = boolAt(c, *g, "snap", gp, true)) {
            out.grid.snap = *sn;
        }
    }
    return out;
}

std::vector<model::Preset> readPresets(Ctx& c, const J& arr, const std::string& path) {
    std::vector<model::Preset> out;
    for (std::size_t i = 0; i < arr.size(); ++i) {
        const J& j = arr[i];
        const auto ip = sub(path, i);
        if (!j.is_object()) {
            c.err("E_TYPE", ip, std::string("expected an object, got ") + typeName(j));
            continue;
        }
        closed(c, j, ip, {"id", "name", "values"});
        model::Preset p;
        if (const auto id = idAt(c, j, "id", ip, true)) {
            p.id = *id;
        }
        if (const auto n = stringAt(c, j, "name", ip, true, 1, 100)) {
            p.name = *n;
        }
        if (const J* vs = objectAt(c, j, "values", ip, true)) {
            const auto vp = sub(ip, "values");
            for (auto it = vs->begin(); it != vs->end(); ++it) {
                const auto ep = sub(vp, it.key());
                if (!it.value().is_object() || it.value().empty()) {
                    c.err("E_TYPE", ep, "expected an object with at least one entry");
                    continue;
                }
                model::PresetEntry e;
                e.control = model::ControlId(it.key());
                for (auto jt = it.value().begin(); jt != it.value().end(); ++jt) {
                    const auto np = sub(ep, jt.key());
                    if (!jt.value().is_number()) {
                        c.err("E_TYPE", np,
                              std::string("expected a number, got ") + typeName(jt.value()));
                        continue;
                    }
                    const double d = jt.value().get<double>();
                    if (d < 0.0 || d > 1.0) {
                        c.err("E_RANGE", np, "preset values are in [0, 1]");
                    }
                    e.values.emplace_back(jt.key(), d);
                }
                p.values.push_back(std::move(e));
            }
        }
        out.push_back(std::move(p));
    }
    return out;
}

foundation::Error toError(std::vector<ValidationIssue> issues) {
    const std::string code = issues.empty() ? "E_JSON_SYNTAX" : issues.front().code;
    const std::string path = issues.empty() ? "" : issues.front().path;
    const std::string message = issues.empty() ? "invalid project" : issues.front().message;
    if (issues.size() > kMaxIssues) {
        issues.resize(kMaxIssues);
    }
    return foundation::Error{foundation::ErrorCategory::validation, code, message, path,
                             std::move(issues)};
}

foundation::Error single(std::string code, std::string path, std::string message) {
    std::vector<ValidationIssue> issues;
    issues.push_back({IssueSeverity::error, std::move(code), std::move(path), std::move(message)});
    return toError(std::move(issues));
}

// ---------------------------------------------------------------- writing

J writeStyle(const model::Style& s) {
    J o = J::object();
    if (s.color) {
        o["color"] = *s.color;
    }
    if (s.showValue) {
        o["showValue"] = *s.showValue;
    }
    if (s.font) {
        J f = J::object();
        if (s.font->size) {
            f["size"] = *s.font->size;
        }
        if (s.font->weight) {
            f["weight"] = *s.font->weight;
        }
        if (s.font->family) {
            f["family"] = *s.font->family;
        }
        o["font"] = std::move(f);
    }
    if (s.icon) {
        o["icon"] = *s.icon;
    }
    if (s.variant) {
        o["variant"] = *s.variant;
    }
    if (s.fillOrigin) {
        o["fillOrigin"] = *s.fillOrigin;
    }
    if (s.align) {
        o["align"] = *s.align;
    }
    if (s.colorMode) {
        o["colorMode"] = *s.colorMode;
    }
    if (s.dimmable) {
        o["dimmable"] = *s.dimmable;
    }
    return o;
}

J writeMessage(const model::BindingTarget& t) {
    J m = J::object();
    const auto channel = [&](const std::optional<std::uint8_t>& ch) {
        if (ch) {
            m["channel"] = static_cast<int>(*ch);
        }
    };
    if (const auto* s = std::get_if<model::NoteSpec>(&t)) {
        m["type"] = "note";
        channel(s->channel);
        if (s->note) {
            m["note"] = static_cast<int>(*s->note);
        }
    } else if (const auto* s2 = std::get_if<model::CcSpec>(&t)) {
        m["type"] = "cc";
        channel(s2->channel);
        m["controller"] = static_cast<int>(s2->controller);
    } else if (const auto* s3 = std::get_if<model::ProgramChangeSpec>(&t)) {
        m["type"] = "programChange";
        channel(s3->channel);
        if (s3->program) {
            m["program"] = static_cast<int>(*s3->program);
        }
    } else if (const auto* s4 = std::get_if<model::PitchBendSpec>(&t)) {
        m["type"] = "pitchBend";
        channel(s4->channel);
    } else if (const auto* s5 = std::get_if<model::ChannelPressureSpec>(&t)) {
        m["type"] = "channelPressure";
        channel(s5->channel);
    }
    return m;
}

J writeBinding(const model::Binding& b) {
    J o = J::object();
    o["id"] = b.id.value();
    o["source"] = b.source;
    o["direction"] = b.direction == model::Direction::in      ? "in"
                     : b.direction == model::Direction::inout ? "inout"
                                                              : "out";
    o["message"] = writeMessage(b.message);
    if (b.range) {
        J r = J::object();
        r["min"] = static_cast<int>(b.range->min);
        r["max"] = static_cast<int>(b.range->max);
        o["range"] = std::move(r);
    }
    return o;
}

J writeControl(const model::Control& c, const registry::ControlTypeRegistry& types) {
    const auto* def = types.find(c.type);
    J o = J::object();
    o["id"] = c.id.value();
    o["type"] = c.type;
    o["name"] = c.name;
    J props = J::object();
    for (const auto& [k, v] : c.props.entries) {
        std::visit([&](const auto& x) { props[k] = x; }, v);
    }
    o["props"] = std::move(props);
    o["style"] = writeStyle(c.style);
    // ponytail: an unregistered type writes bindings/children only when present
    if (def != nullptr ? !def->channels.empty() : !c.bindings.empty()) {
        J bs = J::array();
        for (const auto& b : c.bindings) {
            bs.push_back(writeBinding(b));
        }
        o["bindings"] = std::move(bs);
    }
    if (def != nullptr ? def->container : !c.children.empty()) {
        J cs = J::array();
        for (const auto& ch : c.children) {
            cs.push_back(writeControl(ch, types));
        }
        o["children"] = std::move(cs);
    }
    return o;
}

}  // namespace

// ---------------------------------------------------------------- public

// Silenced: field-by-field read that collects every issue (DATA_MODEL §11)
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
foundation::Result<model::Project> decodeStructural(std::string_view json) {
    if (json.size() > kMaxFileBytes) {
        return single("E_FILE_TOO_LARGE", "", "the file is larger than 16 MiB");
    }
    if (json.size() >= 3 && json.starts_with("\xEF\xBB\xBF")) {
        json.remove_prefix(3);
    }
    const J doc = J::parse(json.begin(), json.end(), nullptr, false);
    if (doc.is_discarded()) {
        return single("E_JSON_SYNTAX", "", "the file is not well-formed JSON");
    }
    if (const auto dup = io::findDuplicateKey(json)) {
        return single("E_DUPLICATE_KEY", *dup, "a key appears twice in one object");
    }
    if (!doc.is_object()) {
        return single("E_NOT_A_PROJECT", "", "the top level must be an object");
    }
    const auto fmt = doc.find("format");
    if (fmt == doc.end() || !fmt->is_string() || fmt->get<std::string>() != "midisurface.project") {
        return single("E_NOT_A_PROJECT", "/format", "format must be \"midisurface.project\"");
    }
    const auto ver = doc.find("schemaVersion");
    if (ver == doc.end() || !ver->is_number_integer() || ver->get<std::int64_t>() < 1) {
        return single("E_VERSION_INVALID", "/schemaVersion",
                      "schemaVersion must be a positive integer");
    }
    if (ver->get<std::int64_t>() > kCurrentSchemaVersion) {
        return single("E_VERSION_NEWER", "/schemaVersion",
                      "the file needs a newer version of the app (schemaVersion " +
                          std::to_string(ver->get<std::int64_t>()) + ")");
    }

    Ctx c;
    model::Project p;
    closed(c, doc, "",
           {"format", "schemaVersion", "id", "meta", "ports", "defaults", "theme", "layoutVariants",
            "pages", "presets"});
    if (const auto id = idAt(c, doc, "id", "", true)) {
        p.id = model::ProjectId(*id);
    }
    if (const J* m = objectAt(c, doc, "meta", "", true)) {
        closed(c, *m, "/meta", {"name", "description", "author", "createdAt", "modifiedAt"});
        p.meta.name = stringAt(c, *m, "name", "/meta", true, 1, 100).value_or("");
        p.meta.description = stringAt(c, *m, "description", "/meta", false, 0, 2000).value_or("");
        p.meta.author = stringAt(c, *m, "author", "/meta", false, 0, 100).value_or("");
        p.meta.createdAt = stringAt(c, *m, "createdAt", "/meta", false, 1, 64);
        p.meta.modifiedAt = stringAt(c, *m, "modifiedAt", "/meta", false, 1, 64);
    }
    if (const J* ps = arrayAt(c, doc, "ports", "", true, 1, 16)) {
        for (std::size_t i = 0; i < ps->size(); ++i) {
            const J& j = (*ps)[i];
            const auto ip = sub("/ports", i);
            if (!j.is_object()) {
                c.err("E_TYPE", ip, std::string("expected an object, got ") + typeName(j));
                continue;
            }
            closed(c, j, ip, {"id", "name"});
            model::LogicalPortDecl d;
            if (const auto id = idAt(c, j, "id", ip, true)) {
                d.id = model::LogicalPortId(*id);
            }
            d.name = stringAt(c, j, "name", ip, true, 1, 100).value_or("");
            p.ports.push_back(std::move(d));
        }
    }
    if (const J* d = objectAt(c, doc, "defaults", "", true)) {
        closed(c, *d, "/defaults", {"port", "channel"});
        if (const auto id = idAt(c, *d, "port", "/defaults", true)) {
            p.defaults.port = model::LogicalPortId(*id);
        }
        if (const auto ch = intAt(c, *d, "channel", "/defaults", true, 1, 16)) {
            p.defaults.channel = static_cast<std::uint8_t>(*ch);
        }
    }
    if (const J* t = objectAt(c, doc, "theme", "", false)) {
        // ponytail: only baseTheme is modelled; V1 theme keys are refused, not dropped
        closed(c, *t, "/theme", {"baseTheme", "id", "name", "colors", "palette", "typeface"});
        for (const char* key : {"id", "name", "colors", "palette", "typeface"}) {
            if (t->contains(key)) {
                c.err("E_FEATURE_NOT_SUPPORTED", sub("/theme", key),
                      std::string("'") + key + "' is not supported in this build");
            }
        }
        if (const auto b = enumAt(c, *t, "baseTheme", "/theme", true, {"builtin.dark"})) {
            p.baseTheme = *b;
        }
    }
    if (const J* vs = arrayAt(c, doc, "layoutVariants", "", true, 1, 8)) {
        for (std::size_t i = 0; i < vs->size(); ++i) {
            const J& j = (*vs)[i];
            if (!j.is_object()) {
                c.err("E_TYPE", sub("/layoutVariants", i),
                      std::string("expected an object, got ") + typeName(j));
                continue;
            }
            p.layoutVariants.push_back(readVariant(c, j, sub("/layoutVariants", i)));
        }
    }
    if (const J* ps = arrayAt(c, doc, "pages", "", true, 1, 100)) {
        for (std::size_t i = 0; i < ps->size(); ++i) {
            const J& j = (*ps)[i];
            if (!j.is_object()) {
                c.err("E_TYPE", sub("/pages", i),
                      std::string("expected an object, got ") + typeName(j));
                continue;
            }
            p.pages.push_back(readPage(c, j, sub("/pages", i)));
        }
    }
    if (const J* pr = arrayAt(c, doc, "presets", "", false, 0, 256)) {
        p.presets = readPresets(c, *pr, "/presets");
    }
    if (!c.issues.empty()) {
        return toError(std::move(c.issues));
    }
    return p;
}

foundation::Result<LoadedProject> ProjectCodec::decode(std::string_view json,
                                                       const registry::ControlTypeRegistry& types) {
    auto structural = decodeStructural(json);
    if (!structural.ok()) {
        return std::move(structural).error();
    }
    model::Project const draft = std::move(structural).value();

    std::vector<ValidationIssue> issues = registry::validate(draft, types);
    auto validated = model::validateProject(draft);
    if (!validated.ok()) {
        auto e = std::move(validated).error();
        if (e.issues.empty() && !foundation::hasErrors(issues)) {
            return e;  // not a validation failure
        }
        issues.insert(issues.begin(), e.issues.begin(), e.issues.end());
        if (!foundation::hasErrors(issues)) {
            return e;  // failed without an error issue: there is no project to build
        }
        return toError(std::move(issues));
    }
    if (foundation::hasErrors(issues)) {
        // errors first would hide nothing: keep order, but never report more than the cap
        return toError(std::move(issues));
    }
    LoadedProject out;
    out.project = std::move(validated).value();
    out.warnings = model::projectWarnings(out.project);
    for (auto& i : issues) {
        if (i.severity == IssueSeverity::warning) {
            out.warnings.push_back(std::move(i));
        }
    }
    return out;
}

std::string ProjectCodec::encode(const model::Project& p,
                                 const registry::ControlTypeRegistry& types) {
    J o = J::object();
    o["format"] = "midisurface.project";
    o["schemaVersion"] = kCurrentSchemaVersion;
    o["id"] = p.id.value();
    J meta = J::object();
    meta["name"] = p.meta.name;
    if (!p.meta.description.empty()) {
        meta["description"] = p.meta.description;
    }
    if (!p.meta.author.empty()) {
        meta["author"] = p.meta.author;
    }
    if (p.meta.createdAt) {
        meta["createdAt"] = *p.meta.createdAt;
    }
    if (p.meta.modifiedAt) {
        meta["modifiedAt"] = *p.meta.modifiedAt;
    }
    o["meta"] = std::move(meta);
    J ports = J::array();
    for (const auto& d : p.ports) {
        J pj = J::object();
        pj["id"] = d.id.value();
        pj["name"] = d.name;
        ports.push_back(std::move(pj));
    }
    o["ports"] = std::move(ports);
    J defaults = J::object();
    defaults["port"] = p.defaults.port.value();
    defaults["channel"] = static_cast<int>(p.defaults.channel);
    o["defaults"] = std::move(defaults);
    J theme = J::object();
    theme["baseTheme"] = p.baseTheme;
    o["theme"] = std::move(theme);
    J variants = J::array();
    for (const auto& v : p.layoutVariants) {
        J vj = J::object();
        vj["id"] = v.id.value();
        vj["name"] = v.name;
        J canvas = J::object();
        canvas["width"] = v.canvasWidth;
        canvas["height"] = v.canvasHeight;
        vj["canvas"] = std::move(canvas);
        vj["fit"] = v.fit == model::FitMode::stretch ? "stretch" : "contain";
        J grid = J::object();
        grid["size"] = v.grid.size;
        grid["snap"] = v.grid.snap;
        vj["grid"] = std::move(grid);
        variants.push_back(std::move(vj));
    }
    o["layoutVariants"] = std::move(variants);
    J pages = J::array();
    for (const auto& pg : p.pages) {
        J pj = J::object();
        pj["id"] = pg.id.value();
        pj["name"] = pg.name;
        J controls = J::array();
        for (const auto& c : pg.controls) {
            controls.push_back(writeControl(c, types));
        }
        pj["controls"] = std::move(controls);
        J layouts = J::object();
        for (const auto& [vid, layout] : pg.layouts) {
            J placements = J::object();
            for (const auto& [cid, pl] : layout.placements) {
                J q = J::object();
                q["x"] = pl.x;
                q["y"] = pl.y;
                q["width"] = pl.width;
                q["height"] = pl.height;
                placements[cid.value()] = std::move(q);
            }
            J lj = J::object();
            lj["placements"] = std::move(placements);
            layouts[vid.value()] = std::move(lj);
        }
        pj["layouts"] = std::move(layouts);
        if (!pg.background.empty()) {
            J bj = J::object();
            if (pg.background.color) {
                std::string upper = *pg.background.color;  // canonical: upper case
                std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char ch) {
                    return static_cast<char>(std::toupper(ch));
                });
                bj["color"] = std::move(upper);
            }
            if (pg.background.image != nullptr && !pg.background.image->empty()) {
                bj["image"] = *pg.background.image;
            }
            if (pg.background.fit != model::BackgroundFit::cover) {
                bj["fit"] =
                    pg.background.fit == model::BackgroundFit::contain ? "contain" : "stretch";
            }
            if (pg.background.dim != model::PageBackground::kDefaultDim) {
                bj["dim"] = pg.background.dim;
            }
            pj["background"] = std::move(bj);
        }
        pages.push_back(std::move(pj));
    }
    o["pages"] = std::move(pages);
    J presets = J::array();
    for (const auto& pr : p.presets) {
        J rj = J::object();
        rj["id"] = pr.id;
        rj["name"] = pr.name;
        J values = J::object();
        for (const auto& e : pr.values) {
            J ej = J::object();
            for (const auto& [src, v] : e.values) {
                ej[src] = v;
            }
            values[e.control.value()] = std::move(ej);
        }
        rj["values"] = std::move(values);
        presets.push_back(std::move(rj));
    }
    o["presets"] = std::move(presets);
    return o.dump(2) + "\n";
}

}  // namespace ms::storage
