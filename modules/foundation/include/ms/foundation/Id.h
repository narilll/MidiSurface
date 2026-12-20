#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <utility>

namespace ms::foundation {

// Strong string id (ARCHITECTURE.md §5.1): Id<A> and Id<B> are unrelated types. It validates
// nothing; the id pattern of DATA_MODEL.md §1 is checked by model and storage.
template <class Tag>
class Id {
public:
    Id() = default;
    explicit Id(std::string value) : value_(std::move(value)) {}

    [[nodiscard]] const std::string& value() const noexcept { return value_; }
    [[nodiscard]] bool isEmpty() const noexcept { return value_.empty(); }

    friend bool operator==(const Id&, const Id&) = default;
    friend auto operator<=>(const Id&, const Id&) = default;

private:
    std::string value_;
};

}  // namespace ms::foundation

template <class Tag>
struct std::hash<ms::foundation::Id<Tag>> {
    std::size_t operator()(const ms::foundation::Id<Tag>& id) const noexcept {
        return std::hash<std::string>{}(id.value());
    }
};
