#pragma once

#include <atomic>
#include <cassert>
#include <cstddef>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

namespace ms::foundation {

// Hands immutable snapshots from the main thread to readers on any thread (ARCHITECTURE.md §9.3).
//
// publish() and collect() are main-thread only. acquire() may be called from any thread; it copies
// the shared_ptr under a spin lock that is held only for that copy, so it never allocates and never
// yields or sleeps (it spins while main swaps the pointer, which is also only a pointer swap).
// A snapshot replaced by publish() moves to a retired list; collect() destroys the retired ones
// nobody else holds, so a reader is never the last owner while the slot is alive.
//
// The destructor releases the current and the retired snapshots. A snapshot a reader still holds
// then dies when that reader releases it, on the reader's thread. The owner closes the readers
// before it destroys the slot.
//
// publish() and collect() assert (debug builds) that they run on the thread that constructed the
// slot. A snapshot's destructor must not call publish() or collect() on its own slot: collect()
// runs it while it iterates the retired list. It may call acquire().
template <class T>
class SnapshotSlot {
public:
    SnapshotSlot() = default;
    SnapshotSlot(const SnapshotSlot&) = delete;
    SnapshotSlot& operator=(const SnapshotSlot&) = delete;
    SnapshotSlot(SnapshotSlot&&) = delete;
    SnapshotSlot& operator=(SnapshotSlot&&) = delete;
    ~SnapshotSlot() = default;

    // [main] makes `next` the current snapshot. `next` must not be null. May allocate (the retired
    // list grows), outside the lock.
    void publish(std::shared_ptr<const T> next) {
        assert(std::this_thread::get_id() == owner_);
        assert(next != nullptr);
        retired_.reserve(retired_.size() + 1);  // so the push_back below cannot fail
        {
            const Guard guard(lock_);
            current_.swap(next);
        }
        if (next != nullptr) {  // the previous snapshot, or null for the first publish
            retired_.push_back(std::move(next));
        }
    }

    // [any thread] the current snapshot; null before the first publish. No allocation.
    [[nodiscard]] std::shared_ptr<const T> acquire() const noexcept {
        const Guard guard(lock_);
        return current_;
    }

    // [main] destroys the retired snapshots that no reader holds; returns how many.
    std::size_t collect() {
        assert(std::this_thread::get_id() == owner_);
        std::size_t freed = 0;
        std::size_t kept = 0;
        for (auto& snapshot : retired_) {
            // A retired snapshot can no longer be acquired, so a count of 1 means only this list
            // holds it. The count is read relaxed; the fence orders the readers' last accesses
            // (their releasing decrements) before the destruction below.
            if (snapshot.use_count() == 1) {
                std::atomic_thread_fence(std::memory_order_acquire);
                snapshot.reset();
                ++freed;
            } else {
                retired_[kept++] = std::move(snapshot);
            }
        }
        retired_.resize(kept);
        return freed;
    }

private:
    class Guard {
    public:
        explicit Guard(std::atomic_flag& flag) noexcept : flag_(flag) {
            while (flag_.test_and_set(std::memory_order_acquire)) {
                while (flag_.test(std::memory_order_relaxed)) {
                }
            }
        }
        Guard(const Guard&) = delete;
        Guard& operator=(const Guard&) = delete;
        Guard(Guard&&) = delete;
        Guard& operator=(Guard&&) = delete;
        ~Guard() { flag_.clear(std::memory_order_release); }

    private:
        std::atomic_flag& flag_;
    };

    [[maybe_unused]] std::thread::id owner_ = std::this_thread::get_id();  // the main thread
    mutable std::atomic_flag lock_;
    std::shared_ptr<const T> current_;               // guarded by lock_
    std::vector<std::shared_ptr<const T>> retired_;  // main thread only
};

}  // namespace ms::foundation
