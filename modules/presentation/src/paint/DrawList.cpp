#include "ms/presentation/paint/DrawList.h"

#include <cmath>
#include <cstdio>
#include <string>

namespace ms::presentation {

namespace {

std::string num(float v) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.2f", static_cast<double>(v));
    std::string s = buf;
    while (!s.empty() && s.back() == '0') {
        s.pop_back();
    }
    if (!s.empty() && s.back() == '.') {
        s.pop_back();
    }
    return s == "-0" ? "0" : s;
}

std::string col(design::Rgba c) {
    char buf[16];
    if (c.a == 255) {
        std::snprintf(buf, sizeof buf, "#%02X%02X%02X", c.r, c.g, c.b);
    } else {
        std::snprintf(buf, sizeof buf, "#%02X%02X%02X%02X", c.r, c.g, c.b, c.a);
    }
    return buf;
}

std::string rect(const foundation::Rect& r) {
    return num(r.x) + " " + num(r.y) + " " + num(r.width) + " " + num(r.height);
}

std::string stroke(const Stroke& s) { return "stroke " + col(s.colour) + " " + num(s.width); }

std::string paint(const Paint& p) {
    if (const auto* f = std::get_if<Fill>(&p)) {
        return "fill " + col(f->colour);
    }
    return stroke(std::get<Stroke>(p));
}

const char* weight(FontWeight w) {
    switch (w) {
    case FontWeight::regular:
        return "regular";
    case FontWeight::medium:
        return "medium";
    case FontWeight::semibold:
        return "semibold";
    }
    return "regular";
}

const char* align(TextAlign a) {
    switch (a) {
    case TextAlign::left:
        return "left";
    case TextAlign::center:
        return "center";
    case TextAlign::right:
        return "right";
    }
    return "left";
}

struct Visitor {
    std::string operator()(const draw::Rectangle& c) const {
        return "rect " + rect(c.rect) + " " + paint(c.paint);
    }
    std::string operator()(const draw::RoundedRectangle& c) const {
        return "rrect " + rect(c.rect) + " r" + num(c.radius) + " " + paint(c.paint);
    }
    std::string operator()(const draw::Ellipse& c) const {
        return "ellipse " + rect(c.rect) + " " + paint(c.paint);
    }
    std::string operator()(const draw::Arc& c) const {
        return "arc " + num(c.centre.x) + " " + num(c.centre.y) + " r" + num(c.radius) + " " +
               num(c.startRadians) + " " + num(c.endRadians) + " " + stroke(c.stroke);
    }
    std::string operator()(const draw::Line& c) const {
        return "line " + num(c.from.x) + " " + num(c.from.y) + " " + num(c.to.x) + " " +
               num(c.to.y) + " " + stroke(c.stroke);
    }
    std::string operator()(const draw::Text& c) const {
        return "text " + rect(c.rect) + " \"" + c.text + "\" " + num(c.font.size) + " " +
               weight(c.font.weight) + " " + col(c.colour) + " " + align(c.align);
    }
};

}  // namespace

std::string toText(const DrawList& list) {
    std::string out;
    for (const auto& command : list.commands) {
        out += std::visit(Visitor{}, command);
        out += '\n';
    }
    return out;
}

}  // namespace ms::presentation
