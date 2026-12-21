#include "CountingAllocator.h"

#include "ms/control_engine/ValueStore.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

using namespace ms::control_engine;
using ms::foundation::AllocationScope;

namespace {

struct Drained {
    std::size_t channel;
    double value;
    ValueOrigin origin;
};

std::vector<Drained> drainAll(ValueStore& store) {
    std::vector<Drained> out;
    const auto count = store.drainDirty(
        [&out](std::size_t c, double v, ValueOrigin o) { out.push_back({c, v, o}); });
    REQUIRE(count == out.size());
    return out;
}

void requireDrained(const Drained& d, std::size_t channel, double value, ValueOrigin origin) {
    CHECK(d.channel == channel);
    CHECK(d.value == value);
    CHECK(d.origin == origin);
}

}  // namespace

TEST_CASE("a new store holds zeros, no origin and no flags", "[unit][control_engine]") {
    ValueStore store(3);
    CHECK(store.channelCount() == 3);
    for (std::size_t c = 0; c < 3; ++c) {
        CHECK(store.value(c) == 0.0);
        CHECK(store.origin(c).kind() == ValueOrigin::Kind::none);
        CHECK_FALSE(store.touched(c));
        CHECK_FALSE(store.isDirty(c));
    }
    CHECK(drainAll(store).empty());
}

TEST_CASE("set marks dirty once until drained", "[unit][control_engine]") {
    ValueStore store(4);
    store.set(2, 0.25, ValueOrigin::gesture());
    store.set(2, 0.75, ValueOrigin::gesture());
    CHECK(store.isDirty(2));
    CHECK_FALSE(store.isDirty(1));

    const auto first = drainAll(store);
    REQUIRE(first.size() == 1);
    CHECK(first[0].channel == 2);
    CHECK(first[0].value == 0.75);  // the latest value, reported once
    CHECK_FALSE(store.isDirty(2));
    CHECK(drainAll(store).empty());
    CHECK(store.value(2) == 0.75);  // draining does not change the value

    store.set(2, 0.5, ValueOrigin::gesture());  // dirty again after a drain
    CHECK(drainAll(store).size() == 1);
}

TEST_CASE("drain reports channels in ascending order across words", "[unit][control_engine]") {
    ValueStore store(130);
    for (const std::size_t c : {129U, 0U, 64U, 63U, 65U, 1U}) {
        store.set(c, 0.5, ValueOrigin::preset());
    }
    const auto drained = drainAll(store);
    const std::vector<std::size_t> expected{0, 1, 63, 64, 65, 129};
    REQUIRE(drained.size() == expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        CHECK(drained[i].channel == expected[i]);
    }
}

TEST_CASE("a set during a drain is reported once by this drain or the next",
          "[unit][control_engine]") {
    ValueStore store(130);
    store.set(5, 0.1, ValueOrigin::gesture());
    store.set(10, 0.1, ValueOrigin::gesture());
    store.set(70, 0.1, ValueOrigin::gesture());
    std::vector<std::size_t> first;
    store.drainDirty([&](std::size_t channel, double, ValueOrigin) {
        first.push_back(channel);
        if (channel == 10) {  // word 0 is already taken: these are for the next drain
            store.set(10, 0.2, ValueOrigin::inbound(1));   // the channel being visited
            store.set(5, 0.3, ValueOrigin::inbound(2));    // lower, already visited, same word
            store.set(20, 0.4, ValueOrigin::inbound(3));   // higher, same word
            store.set(100, 0.5, ValueOrigin::inbound(4));  // other word, not yet taken
        }
        if (channel == 70) {
            store.set(3, 0.6, ValueOrigin::preset());  // other word, already taken
        }
    });
    // 100 was set before its word was taken, so this drain reports it; the others wait.
    CHECK(first == std::vector<std::size_t>{5, 10, 70, 100});

    const auto second = drainAll(store);
    REQUIRE(second.size() == 4);
    requireDrained(second[0], 3, 0.6, ValueOrigin::preset());
    requireDrained(second[1], 5, 0.3, ValueOrigin::inbound(2));
    requireDrained(second[2], 10, 0.2, ValueOrigin::inbound(1));
    requireDrained(second[3], 20, 0.4, ValueOrigin::inbound(3));
    CHECK(drainAll(store).empty());  // each was reported once
}

TEST_CASE("values are clamped to 0..1", "[unit][control_engine]") {
    ValueStore store(1);
    store.set(0, 1.5, ValueOrigin::gesture());
    CHECK(store.value(0) == 1.0);
    store.set(0, -0.5, ValueOrigin::gesture());
    CHECK(store.value(0) == 0.0);
    store.set(0, 0.4, ValueOrigin::gesture());
    CHECK(store.value(0) == 0.4);
    store.set(0, 1.0, ValueOrigin::gesture());
    CHECK(store.value(0) == 1.0);
    store.set(0, std::numeric_limits<double>::infinity(), ValueOrigin::gesture());
    CHECK(store.value(0) == 1.0);
    store.set(0, -std::numeric_limits<double>::infinity(), ValueOrigin::gesture());
    CHECK(store.value(0) == 0.0);
    store.set(0, 0.9, ValueOrigin::gesture());
    store.set(0, std::numeric_limits<double>::quiet_NaN(), ValueOrigin::gesture());
    CHECK(store.value(0) == 0.0);
}

TEST_CASE("origin is recorded", "[unit][control_engine]") {
    ValueStore store(4);
    store.set(0, 0.1, ValueOrigin::gesture());
    store.set(1, 0.2, ValueOrigin::inbound(7));
    store.set(2, 0.3, ValueOrigin::preset());
    store.set(3, 0.4, ValueOrigin::inbound(0xFFFFFFFFU));
    CHECK(store.origin(0) == ValueOrigin::gesture());
    CHECK(store.origin(1) == ValueOrigin::inbound(7));
    CHECK(store.origin(1).kind() == ValueOrigin::Kind::inbound);
    CHECK(store.origin(1).binding() == 7);
    CHECK(store.origin(2) == ValueOrigin::preset());
    CHECK(store.origin(3).binding() == 0xFFFFFFFFU);
    CHECK(store.origin(0) != ValueOrigin::inbound(0));  // binding 0 is not the gesture origin

    const auto drained = drainAll(store);  // the drain carries the origin
    REQUIRE(drained.size() == 4);
    CHECK(drained[1].origin == ValueOrigin::inbound(7));

    store.set(1, 0.5, ValueOrigin::gesture());  // the last writer's origin wins
    CHECK(store.origin(1) == ValueOrigin::gesture());
}

TEST_CASE("touched flag is per channel", "[unit][control_engine]") {
    ValueStore store(3);
    store.setTouched(1, true);
    CHECK_FALSE(store.touched(0));
    CHECK(store.touched(1));
    CHECK_FALSE(store.touched(2));
    store.set(1, 0.5, ValueOrigin::inbound(1));  // a write neither sets nor clears the flag
    CHECK(store.touched(1));
    store.setTouched(1, false);
    CHECK_FALSE(store.touched(1));
    store.setTouched(2, true);
    store.setTouched(2, true);
    CHECK(store.touched(2));
    CHECK_FALSE(store.isDirty(2));  // the flag is not a value change
}

TEST_CASE("an empty store drains nothing", "[unit][control_engine]") {
    ValueStore store(0);
    CHECK(store.channelCount() == 0);
    CHECK(drainAll(store).empty());
}

TEST_CASE("writing, reading and draining allocate nothing", "[unit][control_engine]") {
    ValueStore store(130);
    std::size_t visited = 0;
    double sum = 0;
    const AllocationScope scope;
    for (std::size_t c = 0; c < 130; ++c) {
        store.set(c, 0.5, ValueOrigin::inbound(static_cast<std::uint32_t>(c)));
        store.setTouched(c, c % 2 == 0);
    }
    for (std::size_t c = 0; c < 130; ++c) {
        sum += store.value(c);
        visited +=
            store.touched(c) && store.origin(c).kind() == ValueOrigin::Kind::inbound ? 1U : 0U;
    }
    const auto drained = store.drainDirty([&sum](std::size_t, double v, ValueOrigin) { sum += v; });
    CHECK(scope.allocations() == 0);
    CHECK(scope.deallocations() == 0);
    CHECK(drained == 130);
    CHECK(visited == 65);
    CHECK(sum == 130.0);
}

TEST_CASE("every atomic ValueStore uses is lock free", "[unit][control_engine]") {
    STATIC_REQUIRE(std::atomic<double>::is_always_lock_free);
    STATIC_REQUIRE(std::atomic<std::uint64_t>::is_always_lock_free);
    STATIC_REQUIRE(std::atomic<std::uint8_t>::is_always_lock_free);
    CHECK(std::atomic<double>{}.is_lock_free());
    CHECK(std::atomic<std::uint64_t>{}.is_lock_free());
    CHECK(std::atomic<std::uint8_t>{}.is_lock_free());
}
