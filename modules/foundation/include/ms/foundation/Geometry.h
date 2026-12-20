#pragma once

#include <algorithm>

namespace ms::foundation {

// Plain aggregates; construction normalises nothing (ARCHITECTURE.md §5.1).
struct Point {
    float x = 0;
    float y = 0;
    friend bool operator==(const Point&, const Point&) = default;
};

struct Size {
    float width = 0;
    float height = 0;
    friend bool operator==(const Size&, const Size&) = default;
};

struct Rect {
    float x = 0;
    float y = 0;
    float width = 0;
    float height = 0;

    friend bool operator==(const Rect&, const Rect&) = default;

    [[nodiscard]] float right() const noexcept { return x + width; }
    [[nodiscard]] float bottom() const noexcept { return y + height; }

    // True unless width > 0 and height > 0: a zero, negative or NaN size is empty. A NaN in x or y
    // is not handled and propagates.
    [[nodiscard]] bool isEmpty() const noexcept {
        return !(width > 0 && height > 0);  // NOLINT(readability-simplify-boolean-expr): NaN
    }

    // Half-open: left and top edges are inside, right and bottom edges outside, so adjacent
    // rects never both contain a point. An empty rect contains nothing.
    [[nodiscard]] bool contains(Point p) const noexcept {
        return p.x >= x && p.x < right() && p.y >= y && p.y < bottom();
    }

    // Overlap of positive area; touching rects and empty rects do not intersect.
    [[nodiscard]] bool intersects(const Rect& o) const noexcept {
        return !isEmpty() && !o.isEmpty() && x < o.right() && o.x < right() && y < o.bottom() &&
               o.y < bottom();
    }

    // The overlap, or Rect{} when intersects() is false.
    [[nodiscard]] Rect intersection(const Rect& o) const noexcept {
        if (!intersects(o)) {
            return {};
        }
        const float left = std::max(x, o.x);
        const float top = std::max(y, o.y);
        return {left, top, std::min(right(), o.right()) - left,
                std::min(bottom(), o.bottom()) - top};
    }

    // Smallest rect covering both; an empty operand is ignored (both empty: *this).
    [[nodiscard]] Rect united(const Rect& o) const noexcept {
        if (o.isEmpty()) {
            return *this;
        }
        if (isEmpty()) {
            return o;
        }
        const float left = std::min(x, o.x);
        const float top = std::min(y, o.y);
        return {left, top, std::max(right(), o.right()) - left,
                std::max(bottom(), o.bottom()) - top};
    }

    // Moves each side inwards by amount (negative grows). An axis smaller than twice the amount
    // gets size 0 and keeps its centre.
    [[nodiscard]] Rect inset(float amount) const noexcept {
        Rect r{x + amount, y + amount, width - (2 * amount), height - (2 * amount)};
        if (r.width <= 0) {
            r.x = x + (width / 2);
            r.width = 0;
        }
        if (r.height <= 0) {
            r.y = y + (height / 2);
            r.height = 0;
        }
        return r;
    }
};

}  // namespace ms::foundation
