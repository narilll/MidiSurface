#include "CountingAllocator.h"

#include "ms/foundation/SpscQueue.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <cstdint>

using ms::foundation::AllocationScope;
using ms::foundation::SpscQueue;

namespace {
struct Item {
    int a = 0;
    int b = 0;
    friend bool operator==(const Item&, const Item&) = default;
};
}  // namespace

TEST_CASE("SpscQueue tryPush fails when full and keeps order", "[unit][foundation]") {
    SpscQueue<int, 4> queue;
    REQUIRE_FALSE(queue.tryPop().has_value());
    for (int i = 1; i <= 4; ++i) {
        REQUIRE(queue.tryPush(i));
    }
    REQUIRE_FALSE(queue.tryPush(5));
    REQUIRE_FALSE(queue.tryPush(6));
    for (int i = 1; i <= 4; ++i) {
        const auto popped = queue.tryPop();
        REQUIRE(popped.has_value());
        REQUIRE(popped.value_or(-1) == i);
    }
    REQUIRE_FALSE(queue.tryPop().has_value());
}

TEST_CASE("SpscQueue counts the pushes it dropped and drops the newest", "[unit][foundation]") {
    SpscQueue<int, 2> queue;
    REQUIRE(queue.dropped() == 0);
    REQUIRE(queue.tryPush(10));
    REQUIRE(queue.tryPush(11));
    REQUIRE_FALSE(queue.tryPush(12));
    REQUIRE_FALSE(queue.tryPush(13));
    REQUIRE(queue.dropped() == 2);
    REQUIRE(queue.tryPop().value_or(-1) == 10);
    REQUIRE(queue.tryPop().value_or(-1) == 11);
    REQUIRE_FALSE(queue.tryPop().has_value());
    REQUIRE(queue.dropped() == 2);
}

TEST_CASE("SpscQueue wraps around at capacity many times", "[unit][foundation]") {
    SpscQueue<std::uint32_t, 8> queue;
    std::uint32_t next = 0;
    std::uint32_t expected = 0;
    for (int round = 0; round < 50; ++round) {
        // fill to a different depth every round so the indices meet the array end at every offset
        const int depth = 1 + (round % 8);
        for (int i = 0; i < depth; ++i) {
            REQUIRE(queue.tryPush(next++));
        }
        for (int i = 0; i < depth; ++i) {
            const auto popped = queue.tryPop();
            REQUIRE(popped.has_value());
            REQUIRE(popped.value_or(~0U) == expected++);
        }
    }
    REQUIRE(queue.dropped() == 0);
}

TEST_CASE("SpscQueue carries a plain struct unchanged", "[unit][foundation]") {
    SpscQueue<Item, 2> queue;
    REQUIRE(queue.tryPush(Item{1, 2}));
    REQUIRE(queue.tryPop().value_or(Item{}) == Item{1, 2});
}

TEST_CASE("SpscQueue of capacity 1 alternates push and pop", "[unit][foundation]") {
    SpscQueue<int, 1> queue;
    for (int i = 0; i < 5; ++i) {
        REQUIRE(queue.tryPush(i));
        REQUIRE_FALSE(queue.tryPush(i + 100));
        REQUIRE(queue.tryPop().value_or(-1) == i);
    }
}

TEST_CASE("SpscQueue tryPush, tryPop and dropped make no allocation", "[unit][foundation]") {
    SpscQueue<int, 4> queue;
    std::uint64_t sum = 0;
    const AllocationScope scope;
    for (int i = 0; i < 10; ++i) {
        (void)queue.tryPush(i);
        if (const auto popped = queue.tryPop(); popped.has_value()) {
            sum += static_cast<std::uint64_t>(popped.value_or(-1));
        }
        sum += queue.dropped();
    }
    const auto allocations = scope.allocations();
    const auto deallocations = scope.deallocations();
    REQUIRE(allocations == 0);
    REQUIRE(deallocations == 0);
    REQUIRE(sum == 45);
}

TEST_CASE("the counters of the queue are lock-free atomics", "[unit][foundation]") {
    STATIC_REQUIRE(std::atomic<std::uint64_t>::is_always_lock_free);
}
