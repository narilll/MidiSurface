#pragma once

#include "ms/control_engine/ValueOrigin.h"

#include <atomic>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <thread>
#include <vector>

namespace ms::control_engine {

// The runtime value of every channel, shared by the midi-input threads and the main thread
// (ARCHITECTURE.md §5.9, §9.2, §9.3). Channels are the plain indices 0..channelCount()-1 fixed at
// construction; a channel outside that range is a programming error (asserted in debug builds).
//
// Every operation except construction and drainDirty() may run on any thread, never allocates,
// never blocks and never logs. A value, an origin and a touched flag are each one lock-free
// atomic; a reader sees one value that was written, never a mixture. Value and origin are two
// atomics: a reader that races two writers can see the value of one and the origin of the other.
// The dirty bits are one bit per channel in 64-bit words.
//
// drainDirty() is main-thread only (the thread that constructed the store; asserted in debug
// builds): it is the once-per-frame pull of REQ-ARCH-013.
class ValueStore {
public:
    // [main] Allocates; every value is 0, every origin `none`, every flag clear.
    explicit ValueStore(std::size_t channelCount);
    ValueStore(const ValueStore&) = delete;
    ValueStore& operator=(const ValueStore&) = delete;
    ValueStore(ValueStore&&) = delete;
    ValueStore& operator=(ValueStore&&) = delete;
    ~ValueStore() = default;

    [[nodiscard]] std::size_t channelCount() const noexcept { return values_.size(); }

    // [any thread] Stores `value` clamped to 0..1 (NaN becomes 0), records `origin` and marks the
    // channel dirty. Setting a dirty channel again only replaces the value: one drain reports it
    // once, with the latest value.
    void set(std::size_t channel, double value, ValueOrigin origin) noexcept {
        assert(channel < values_.size());
        values_[channel].store(clamp01(value), std::memory_order_relaxed);
        origins_[channel].store(origin.toBits(), std::memory_order_relaxed);
        // release: a drain that clears the bit sees the value and the origin written above
        dirty_[channel / kWordBits].fetch_or(bitOf(channel), std::memory_order_release);
    }

    // [any thread]
    [[nodiscard]] double value(std::size_t channel) const noexcept {
        assert(channel < values_.size());
        return values_[channel].load(std::memory_order_relaxed);
    }
    [[nodiscard]] ValueOrigin origin(std::size_t channel) const noexcept {
        assert(channel < origins_.size());
        return ValueOrigin::fromBits(origins_[channel].load(std::memory_order_relaxed));
    }
    [[nodiscard]] bool isDirty(std::size_t channel) const noexcept {
        assert(channel < values_.size());
        return (dirty_[channel / kWordBits].load(std::memory_order_relaxed) & bitOf(channel)) != 0;
    }

    // [any thread] The touched flag (touch priority, REQ-MAP-004). Only the engine on the main
    // thread sets and clears it; inbound threads read it.
    void setTouched(std::size_t channel, bool touched) noexcept {
        assert(channel < touched_.size());
        touched_[channel].store(touched ? 1U : 0U, std::memory_order_relaxed);
    }
    [[nodiscard]] bool touched(std::size_t channel) const noexcept {
        assert(channel < touched_.size());
        return touched_[channel].load(std::memory_order_relaxed) != 0;
    }

    // [main] Calls visit(channel, value, origin) once for every channel that was dirty, in
    // ascending channel order, and clears its dirty bit; returns how many. A write that lands
    // while the drain runs is reported by this drain or by the next one, never lost. The visitor is
    // taken by value (capture by reference to keep state); must not call drainDirty(); it is not
    // stored, so draining allocates nothing.
    template <class Visitor>
    std::size_t drainDirty(Visitor visit) {
        assert(std::this_thread::get_id() == owner_);
        std::size_t reported = 0;
        for (std::size_t w = 0; w < dirty_.size(); ++w) {
            // acquire: pairs with the release in set()
            std::uint64_t bits = dirty_[w].exchange(0, std::memory_order_acquire);
            while (bits != 0) {
                const auto channel =
                    (w * kWordBits) + static_cast<std::size_t>(std::countr_zero(bits));
                bits &= bits - 1;  // clear the lowest set bit
                visit(channel, value(channel), origin(channel));
                ++reported;
            }
        }
        return reported;
    }

private:
    static constexpr std::size_t kWordBits = 64;

    static_assert(std::atomic<double>::is_always_lock_free);
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
    static_assert(std::atomic<std::uint8_t>::is_always_lock_free);

    [[nodiscard]] static std::uint64_t bitOf(std::size_t channel) noexcept {
        return std::uint64_t{1} << (channel % kWordBits);
    }
    [[nodiscard]] static double clamp01(double v) noexcept {
        if (!(v > 0.0)) {  // NOLINT(readability-simplify-boolean-expr): also NaN
            return 0.0;
        }
        return v > 1.0 ? 1.0 : v;
    }

    std::vector<std::atomic<double>> values_;
    std::vector<std::atomic<std::uint64_t>> origins_;
    std::vector<std::atomic<std::uint8_t>> touched_;
    std::vector<std::atomic<std::uint64_t>> dirty_;
    [[maybe_unused]] std::thread::id owner_ = std::this_thread::get_id();
};

}  // namespace ms::control_engine
