#include "CountingAllocator.h"
#include "StressConfig.h"

#include "ms/control_engine/ValueStore.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <atomic>
#include <barrier>
#include <cstddef>
#include <cstdint>
#include <random>
#include <thread>
#include <vector>

using namespace ms::control_engine;
using namespace ms::foundation;

namespace {

constexpr std::size_t kChannels = 70;        // spans two dirty words
constexpr std::size_t kControlChannels = 4;  // touched by main before the start, never cleared
constexpr std::size_t kToggledChannels = 4;  // channels 4..7: main toggles them while inbound reads
constexpr std::uint64_t kBurst = 16;         // writes per thread and round
constexpr std::uint64_t kLevels = 1024;      // every written value is n / kLevels, exactly

// What a worker records; nothing else leaves its thread before join (TESTING.md §9 rule 3).
struct WriterResult {
    std::size_t allocations = 99;
    std::size_t deallocations = 99;
    std::uint64_t controlSeenClear = 0;
};

// What the main role saw in the drains. Per channel: the last reported value and origin, which
// start as the state of a store nobody has written.
struct DrainLog {
    std::vector<double> lastValue = std::vector<double>(kChannels, 0.0);
    std::vector<ValueOrigin> lastOrigin = std::vector<ValueOrigin>(kChannels);
    std::uint64_t foreignValues = 0;
    std::uint64_t badOrigins = 0;
    std::uint64_t outOfOrder = 0;
    std::uint64_t staleAfterRound = 0;  // channels whose last report differs from the store
    std::uint64_t dirtyAfterRound = 0;  // channels still dirty after the round's last drain
};

double levelValue(std::uint64_t n) { return static_cast<double>(n) / static_cast<double>(kLevels); }

bool isLevel(double v) {
    const double scaled = v * static_cast<double>(kLevels);
    return v >= 0.0 && v <= 1.0 &&
           scaled == static_cast<double>(static_cast<std::uint64_t>(scaled));
}

void drainInto(ValueStore& store, DrainLog& log) {
    std::size_t previous = 0;
    bool first = true;
    store.drainDirty([&](std::size_t channel, double value, ValueOrigin origin) {
        log.lastValue.at(channel) = value;
        log.lastOrigin.at(channel) = origin;
        log.foreignValues += isLevel(value) ? 0U : 1U;
        log.badOrigins += origin.kind() == ValueOrigin::Kind::none ? 1U : 0U;
        log.outOfOrder += (!first && channel <= previous) ? 1U : 0U;
        previous = channel;
        first = false;
    });
}

// Main role, after the round's last drain, while the writers wait at the next barrier: what was
// last reported must be what the store holds, and no bit may be left.
void checkRound(const ValueStore& store, DrainLog& log) {
    for (std::size_t c = 0; c < kChannels; ++c) {
        const bool same =
            log.lastValue[c] == store.value(c) && log.lastOrigin[c] == store.origin(c);
        log.staleAfterRound += same ? 0U : 1U;
        log.dirtyAfterRound += store.isDirty(c) ? 1U : 0U;
    }
}

using Sync = std::barrier<>;

void inboundWriter(ValueStore& store, Sync& sync, std::uint64_t rounds, std::uint64_t seed,
                   std::uint32_t binding, WriterResult& result) {
    std::mt19937_64 random(seed);
    const AllocationScope scope;
    for (std::uint64_t round = 0; round < rounds; ++round) {
        sync.arrive_and_wait();  // start of the burst
        for (std::uint64_t i = 0; i < kBurst; ++i) {
            const std::size_t channel = random() % kChannels;
            const std::size_t probe = random() % (kControlChannels + kToggledChannels);
            const bool flag = store.touched(probe);  // channels 4..7 change under this read
            result.controlSeenClear += (probe < kControlChannels && !flag) ? 1U : 0U;
            store.set(channel, levelValue(random() % (kLevels + 1)), ValueOrigin::inbound(binding));
        }
        sync.arrive_and_wait();  // end of the burst
    }
    result.allocations = scope.allocations();
    result.deallocations = scope.deallocations();
}

void requireClean(const std::array<WriterResult, 2>& results, std::size_t mainAllocations,
                  std::size_t mainDeallocations, const DrainLog& log) {
    CHECK(mainAllocations == 0);
    CHECK(mainDeallocations == 0);
    for (const auto& r : results) {
        CHECK(r.allocations == 0);
        CHECK(r.deallocations == 0);
        CHECK(r.controlSeenClear == 0);  // a flag main set and never cleared is never seen clear
    }
    CHECK(log.foreignValues == 0);  // no torn value: every drained value was written
    CHECK(log.badOrigins == 0);
    CHECK(log.outOfOrder == 0);
    CHECK(log.staleAfterRound == 0);  // the last report equals the store after every round
    CHECK(log.dirtyAfterRound == 0);  // no dirty bit is left after a round's last drain
}

}  // namespace

// TESTING.md §9, row ValueStore: this thread plays the main role (gesture writes, touched flags and
// the frame drain, the thread ARCHITECTURE.md §9.2 assigns the drain to); two threads play
// midi-input. The three meet at a barrier before and after every burst of writes; main drains after
// each of its own writes, and once more at the end of the burst, where the writers are quiet.
TEST_CASE("ValueStore concurrent gesture and inbound writers", "[stress][control_engine]") {
    constexpr std::size_t inboundWriters = 2;
    const std::uint64_t rounds = stressIterations(20'000);
    const std::uint64_t seed = stressSeed();
    INFO("iterations (rounds of " << kBurst << " writes per thread) " << rounds
                                  << ", MS_STRESS_SEED=" << seed);

    ValueStore store(kChannels);
    DrainLog log;
    std::array<WriterResult, inboundWriters> results;
    for (std::size_t c = 0; c < kControlChannels; ++c) {
        store.setTouched(c, true);
    }

    Sync sync{inboundWriters + 1};
    std::vector<std::thread> threads;
    threads.reserve(inboundWriters);
    for (std::size_t t = 0; t < inboundWriters; ++t) {
        threads.emplace_back([&, t] {
            inboundWriter(store, sync, rounds, seed + t + 1, static_cast<std::uint32_t>(t),
                          results.at(t));
        });
    }

    std::mt19937_64 random(seed);
    std::size_t mainAllocations = 99;
    std::size_t mainDeallocations = 99;
    {
        const AllocationScope scope;
        for (std::uint64_t round = 0; round < rounds; ++round) {
            sync.arrive_and_wait();  // start of the burst
            for (std::uint64_t i = 0; i < kBurst; ++i) {
                store.set(random() % kChannels, levelValue(random() % (kLevels + 1)),
                          ValueOrigin::gesture());
                store.setTouched(kControlChannels + (random() % kToggledChannels),
                                 (random() & 1U) != 0);
                drainInto(store, log);
            }
            sync.arrive_and_wait();  // end of the burst: the writers are quiet
            drainInto(store, log);
            checkRound(store, log);
        }
        mainAllocations = scope.allocations();
        mainDeallocations = scope.deallocations();
    }
    for (auto& thread : threads) {
        thread.join();
    }

    requireClean(results, mainAllocations, mainDeallocations, log);
    for (std::size_t c = 0; c < kControlChannels; ++c) {
        CHECK(store.touched(c));
    }
    CHECK(store.drainDirty([](std::size_t, double, ValueOrigin) {}) == 0);
}
