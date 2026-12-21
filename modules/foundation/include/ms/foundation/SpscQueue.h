#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <type_traits>

namespace ms::foundation {

// Fixed-capacity queue for exactly one producer thread (tryPush) and one consumer thread
// (tryPop); ARCHITECTURE.md §9.3. Lock-free, no allocation after construction. A push onto a full
// queue is refused: the newest item is dropped and counted (dropped()).
//
// T is plain data (trivially copyable, default-constructible): the storage is a plain array, and no
// destructor can run on the wrong thread. Capacity items fit; Capacity is a power of two.
template <class T, std::size_t Capacity>
class SpscQueue {
    static_assert(Capacity > 0 && (Capacity & (Capacity - 1)) == 0,
                  "Capacity must be a power of two");
    static_assert(std::is_trivially_copyable_v<T> && std::is_default_constructible_v<T>,
                  "SpscQueue carries plain data");
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free, "MIDI_SPEC.md §15.2");

public:
    // [producer] true if the item was queued; false if the queue was full (counted in dropped()).
    bool tryPush(const T& item) noexcept {
        const std::uint64_t tail = tail_.load(std::memory_order_relaxed);
        if (tail - head_.load(std::memory_order_acquire) == Capacity) {
            dropped_.fetch_add(1, std::memory_order_relaxed);
            return false;
        }
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-constant-array-index): index is masked
        items_[tail & kMask] = item;
        tail_.store(tail + 1, std::memory_order_release);
        return true;
    }

    // [consumer] the oldest item, or empty if there is none.
    [[nodiscard]] std::optional<T> tryPop() noexcept {
        const std::uint64_t head = head_.load(std::memory_order_relaxed);
        if (head == tail_.load(std::memory_order_acquire)) {
            return std::nullopt;
        }
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-constant-array-index): index is masked
        const T item = items_[head & kMask];
        head_.store(head + 1, std::memory_order_release);
        return item;
    }

    // [any thread] how many pushes were refused since construction.
    [[nodiscard]] std::uint64_t dropped() const noexcept {
        return dropped_.load(std::memory_order_relaxed);
    }

private:
    static constexpr std::uint64_t kMask = Capacity - 1;

    std::array<T, Capacity> items_{};
    // Free-running indices (item i lives at i & kMask); tail - head is the fill level.
    // ponytail: producer and consumer indices share a cache line (false sharing). Pad them to
    // separate lines if a measurement at gate G3 shows the queue on the critical path.
    std::atomic<std::uint64_t> head_{0};  // written by the consumer
    std::atomic<std::uint64_t> tail_{0};  // written by the producer
    std::atomic<std::uint64_t> dropped_{0};
};

}  // namespace ms::foundation
