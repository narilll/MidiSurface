#include "CountingAllocator.h"
#include "StressConfig.h"

#include "ms/foundation/SnapshotSlot.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <latch>
#include <memory>
#include <random>
#include <thread>
#include <vector>

using namespace ms::foundation;

namespace {

constexpr std::uint64_t kPoison = ~std::uint64_t{0};

struct Tracker {
    std::atomic<std::uint64_t> created{0};
    std::atomic<std::uint64_t> destroyed{0};
    std::atomic<std::uint64_t> destroyedOffMain{0};
    std::thread::id mainRole;
};

// Every field of one snapshot holds its version; the destructor poisons them, so a reader that
// still sees a destroyed snapshot reads kPoison (and ThreadSanitizer sees the write).
struct Snapshot {
    Snapshot(std::uint64_t v, Tracker* t) : tracker(t) {
        values.fill(v);
        tracker->created.fetch_add(1, std::memory_order_relaxed);
    }
    Snapshot(const Snapshot&) = delete;
    Snapshot& operator=(const Snapshot&) = delete;
    Snapshot(Snapshot&&) = delete;
    Snapshot& operator=(Snapshot&&) = delete;
    ~Snapshot() {
        values.fill(kPoison);
        tracker->destroyed.fetch_add(1, std::memory_order_relaxed);
        if (std::this_thread::get_id() != tracker->mainRole) {
            tracker->destroyedOffMain.fetch_add(1, std::memory_order_relaxed);
        }
    }
    std::array<std::uint64_t, 8> values{};
    Tracker* tracker;

    [[nodiscard]] bool consistent() const {
        for (const auto value : values) {
            if (value != values[0] || value == kPoison) {
                return false;
            }
        }
        return true;
    }
};

struct ReaderResult {
    std::uint64_t acquires = 0;
    std::uint64_t inconsistent = 0;
    std::uint64_t wentBackwards = 0;
    std::uint64_t lastVersion = 0;
    std::size_t allocations = 99;
    std::size_t deallocations = 99;
};

}  // namespace

using Slot = SnapshotSlot<Snapshot>;

namespace {

// Acquire in a loop and keep a few snapshots for further rounds while the slot moves on.
void readLoop(const Slot& slot, const std::atomic<bool>& publisherDone, std::uint64_t seed,
              ReaderResult& result) {
    constexpr std::size_t heldMax = 4;
    std::mt19937_64 random(seed);
    std::array<std::shared_ptr<const Snapshot>, heldMax> held;
    const AllocationScope scope;
    while (!publisherDone.load(std::memory_order_acquire)) {
        auto snapshot = slot.acquire();
        ++result.acquires;
        if (snapshot == nullptr || !snapshot->consistent()) {
            ++result.inconsistent;
        } else {
            const auto version = snapshot->values.at(0);
            result.wentBackwards += version < result.lastVersion ? 1U : 0U;
            result.lastVersion = version;
        }
        held.at(random() % heldMax) = std::move(snapshot);
        for (const auto& old : held) {
            if (old != nullptr && !old->consistent()) {
                ++result.inconsistent;
            }
        }
    }
    for (auto& old : held) {
        old.reset();
    }
    result.allocations = scope.allocations();
    result.deallocations = scope.deallocations();
}

}  // namespace

// After join: every reader saw only consistent, non-decreasing snapshots and did not allocate or
// free.
static std::uint64_t requireCleanReaders(const std::array<ReaderResult, 4>& results) {
    std::uint64_t acquires = 0;
    for (const auto& result : results) {
        REQUIRE(result.inconsistent == 0);
        REQUIRE(result.wentBackwards == 0);
        REQUIRE(result.allocations == 0);
        REQUIRE(result.deallocations == 0);
        acquires += result.acquires;
    }
    return acquires;
}

// TESTING.md §9: the main role (this thread) publishes and collects, four readers acquire and hold
// snapshots.
TEST_CASE("SnapshotSlot readers never see a torn or destroyed snapshot", "[stress][foundation]") {
    constexpr std::size_t readerCount = 4;
    const std::uint64_t versions = stressIterations(200'000);
    const std::uint64_t seed = stressSeed();
    INFO("iterations " << versions << ", MS_STRESS_SEED=" << seed);

    Tracker tracker;
    tracker.mainRole = std::this_thread::get_id();
    std::array<ReaderResult, readerCount> results;
    std::atomic<bool> publisherDone{false};
    std::uint64_t collectsThatFreed = 0;
    std::uint64_t aliveAfterFinalCollect = 99;
    {
        Slot slot;
        slot.publish(std::make_shared<const Snapshot>(0, &tracker));
        std::latch go{readerCount + 1};
        std::vector<std::thread> readers;
        readers.reserve(readerCount);
        for (std::size_t r = 0; r < readerCount; ++r) {
            readers.emplace_back([&slot, &publisherDone, &go, &results, seed, r] {
                go.arrive_and_wait();
                readLoop(slot, publisherDone, seed + r, results.at(r));
            });
        }
        go.arrive_and_wait();
        for (std::uint64_t v = 1; v <= versions; ++v) {
            slot.publish(std::make_shared<const Snapshot>(v, &tracker));
            collectsThatFreed += slot.collect() > 0 ? 1U : 0U;
        }
        publisherDone.store(true, std::memory_order_release);
        for (auto& reader : readers) {
            reader.join();
        }
        static_cast<void>(slot.collect());
        aliveAfterFinalCollect = tracker.created.load() - tracker.destroyed.load();
    }

    const std::uint64_t acquires = requireCleanReaders(results);
    REQUIRE(acquires > 0);
    REQUIRE(collectsThatFreed > 0);
    REQUIRE(aliveAfterFinalCollect == 1);  // only the current snapshot
    REQUIRE(tracker.created.load() == versions + 1);
    REQUIRE(tracker.destroyed.load() == versions + 1);  // the slot's destructor released the last
    REQUIRE(tracker.destroyedOffMain.load() == 0);      // no reader was ever the last owner
}
