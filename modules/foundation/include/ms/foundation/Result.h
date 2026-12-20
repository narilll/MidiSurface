#pragma once

#include "ms/foundation/Error.h"

#include <cassert>
#include <optional>
#include <type_traits>
#include <utility>
#include <variant>

namespace ms::foundation {

// Success value or error (ARCHITECTURE.md §11, ADR-15). C++20 has no std::expected. No exceptions:
// value() on an error and error() on a value are programming errors and assert in debug builds.
// The class is [[nodiscard]], so every function returning a Result is too.
template <class T, class E = Error>
class [[nodiscard]] Result {
    static_assert(!std::is_same_v<T, E>, "Result<T, E> needs distinct T and E");

public:
    Result(T value) : data_(std::in_place_index<0>, std::move(value)) {}
    Result(E error) : data_(std::in_place_index<1>, std::move(error)) {}

    [[nodiscard]] bool ok() const noexcept { return data_.index() == 0; }

    [[nodiscard]] T& value() & noexcept {
        assert(ok());
        return *std::get_if<0>(&data_);
    }
    [[nodiscard]] const T& value() const& noexcept {
        assert(ok());
        return *std::get_if<0>(&data_);
    }
    // The rvalue overloads return by value: a reference into a temporary Result would dangle in
    // `for (auto& x : f().value())`.
    [[nodiscard]] T value() && noexcept(std::is_nothrow_move_constructible_v<T>) {
        assert(ok());
        return std::move(*std::get_if<0>(&data_));
    }

    [[nodiscard]] E& error() & noexcept {
        assert(!ok());
        return *std::get_if<1>(&data_);
    }
    [[nodiscard]] const E& error() const& noexcept {
        assert(!ok());
        return *std::get_if<1>(&data_);
    }
    [[nodiscard]] E error() && noexcept(std::is_nothrow_move_constructible_v<E>) {
        assert(!ok());
        return std::move(*std::get_if<1>(&data_));
    }

    // f(T) -> U; an error passes through unchanged and f does not run.
    template <class F>
    [[nodiscard]] auto map(F&& f) const& -> Result<std::invoke_result_t<F, const T&>, E> {
        using R = Result<std::invoke_result_t<F, const T&>, E>;
        return ok() ? R{std::forward<F>(f)(value())} : R{error()};
    }
    template <class F>
    [[nodiscard]] auto map(F&& f) && -> Result<std::invoke_result_t<F, T&&>, E> {
        using R = Result<std::invoke_result_t<F, T&&>, E>;
        return ok() ? R{std::forward<F>(f)(std::move(*this).value())} : R{std::move(*this).error()};
    }

    // f(T) -> Result<U, E>; the first error ends the chain and f does not run after it.
    template <class F>
    [[nodiscard]] auto andThen(F&& f) const& -> std::invoke_result_t<F, const T&> {
        using R = std::invoke_result_t<F, const T&>;
        return ok() ? std::forward<F>(f)(value()) : R{error()};
    }
    template <class F>
    [[nodiscard]] auto andThen(F&& f) && -> std::invoke_result_t<F, T&&> {
        using R = std::invoke_result_t<F, T&&>;
        return ok() ? std::forward<F>(f)(std::move(*this).value()) : R{std::move(*this).error()};
    }

private:
    std::variant<T, E> data_;
};

// No value: success carries nothing.
template <class E>
class [[nodiscard]] Result<void, E> {
public:
    Result() = default;
    Result(E error) : error_(std::move(error)) {}

    [[nodiscard]] bool ok() const noexcept { return !error_.has_value(); }

    // NOLINTBEGIN(bugprone-unchecked-optional-access): every access below follows the documented
    // precondition on ok(), which is asserted, as in Result<T, E>.
    [[nodiscard]] E& error() & noexcept {
        assert(!ok());
        return *error_;
    }
    [[nodiscard]] const E& error() const& noexcept {
        assert(!ok());
        return *error_;
    }
    [[nodiscard]] E error() && noexcept(std::is_nothrow_move_constructible_v<E>) {
        assert(!ok());
        return std::move(*error_);
    }

    template <class F>
    [[nodiscard]] auto map(F&& f) const -> Result<std::invoke_result_t<F>, E> {
        using R = Result<std::invoke_result_t<F>, E>;
        return ok() ? R{std::forward<F>(f)()} : R{*error_};
    }

    template <class F>
    [[nodiscard]] auto andThen(F&& f) const -> std::invoke_result_t<F> {
        using R = std::invoke_result_t<F>;
        return ok() ? std::forward<F>(f)() : R{*error_};
    }
    // NOLINTEND(bugprone-unchecked-optional-access)

private:
    std::optional<E> error_;
};

}  // namespace ms::foundation
