#include "CountingAllocator.h"

#include "ms/foundation/SnapshotSlot.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>

using ms::foundation::AllocationScope;
using ms::foundation::SnapshotSlot;

namespace {
struct Counted {
    explicit Counted(int v, int* alive) : value(v), aliveCounter(alive) { ++*aliveCounter; }
    Counted(const Counted&) = delete;
    Counted& operator=(const Counted&) = delete;
    Counted(Counted&&) = delete;
    Counted& operator=(Counted&&) = delete;
    ~Counted() { --*aliveCounter; }
    int value;
    int* aliveCounter;
};

std::shared_ptr<const Counted> make(int value, int& alive) {
    return std::make_shared<const Counted>(value, &alive);
}
}  // namespace

TEST_CASE("SnapshotSlot acquire is null before the first publish", "[unit][foundation]") {
    const SnapshotSlot<int> slot;
    REQUIRE(slot.acquire() == nullptr);
}

TEST_CASE("SnapshotSlot acquire returns the last published snapshot", "[unit][foundation]") {
    SnapshotSlot<int> slot;
    slot.publish(std::make_shared<const int>(1));
    const auto first = slot.acquire();
    REQUIRE(first != nullptr);
    REQUIRE(*first == 1);
    slot.publish(std::make_shared<const int>(2));
    slot.publish(std::make_shared<const int>(3));
    const auto last = slot.acquire();
    REQUIRE(last != nullptr);
    REQUIRE(*last == 3);
    REQUIRE(slot.acquire() == slot.acquire());
}

TEST_CASE("SnapshotSlot collect frees only unreferenced snapshots", "[unit][foundation]") {
    int alive = 0;
    SnapshotSlot<Counted> slot;
    slot.publish(make(1, alive));
    auto held = slot.acquire();  // a reader holds snapshot 1
    slot.publish(make(2, alive));
    slot.publish(make(3, alive));  // snapshot 2 is retired and unreferenced
    REQUIRE(alive == 3);
    REQUIRE(slot.collect() == 1);  // only snapshot 2
    REQUIRE(alive == 2);
    REQUIRE(held->value == 1);
    REQUIRE(slot.collect() == 0);  // the reader still holds snapshot 1
    REQUIRE(alive == 2);
    held.reset();
    REQUIRE(slot.collect() == 1);
    REQUIRE(alive == 1);  // only the current one
    REQUIRE(slot.acquire() != nullptr);
    REQUIRE(slot.acquire()->value == 3);
}

TEST_CASE("SnapshotSlot never frees the current snapshot in collect", "[unit][foundation]") {
    int alive = 0;
    SnapshotSlot<Counted> slot;
    slot.publish(make(1, alive));
    REQUIRE(slot.collect() == 0);
    REQUIRE(alive == 1);
}

TEST_CASE("SnapshotSlot destroys current and retired snapshots with itself", "[unit][foundation]") {
    int alive = 0;
    {
        SnapshotSlot<Counted> slot;
        slot.publish(make(1, alive));
        slot.publish(make(2, alive));
        slot.publish(make(3, alive));
        REQUIRE(alive == 3);
    }
    REQUIRE(alive == 0);
}

TEST_CASE("a snapshot a reader holds outlives the slot", "[unit][foundation]") {
    int alive = 0;
    std::shared_ptr<const Counted> held;
    {
        SnapshotSlot<Counted> slot;
        slot.publish(make(7, alive));
        held = slot.acquire();
    }
    REQUIRE(alive == 1);
    REQUIRE(held->value == 7);
    held.reset();
    REQUIRE(alive == 0);
}

TEST_CASE("SnapshotSlot acquire makes no allocation", "[unit][foundation]") {
    SnapshotSlot<int> slot;
    slot.publish(std::make_shared<const int>(5));
    int sum = 0;
    const AllocationScope scope;
    for (int i = 0; i < 10; ++i) {
        const auto snapshot = slot.acquire();
        sum += snapshot != nullptr ? *snapshot : 0;
    }
    const auto allocations = scope.allocations();
    const auto deallocations = scope.deallocations();
    REQUIRE(allocations == 0);
    REQUIRE(deallocations == 0);
    REQUIRE(sum == 50);
}
