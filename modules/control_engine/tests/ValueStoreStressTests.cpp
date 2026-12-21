#include "CountingAllocator.h"
#include "StressConfig.h"

#include "ms/control_engine/ValueStore.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <latch>
#include <random>
#include <thread>
#include <vector>

using namespace ms::control_engine;
using namespace ms::foundation;

namespace {

constexpr std::size_t kChannels = 70;        // spans two dirty words
constexpr std::size_t kTouchedChannels = 4;  // touched by main before any writer starts
constexpr std::uint64_t kLevels = 1024;      // every written value is n / kLevels, exactly

// What a worker records; nothing else leaves its thread before join (TESTING.md §9 rule 3).
struct WriterResult {
    std::size_t allocations = 99;
    std::size_t deallocations = 99;
    std::uint64_t touchedSeenClear = 0;
};

struct DrainLog {
    std::vector<std::uint64_t> reports = std::vector<std::uint64_t>(kChannels, 0);
    std::vector<double> last = std::vector<double>(kChannels, -1.0);
    std::uint64_t foreignValues = 0;
    std::uint64_t badOrigins = 0;
    std::uint64_t outOfOrder = 0;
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
        log.reports.at(channel) += 1;
        log.last.at(channel) = value;
        log.foreignValues += isLevel(value) ? 0U : 1U;
        log.badOrigins += origin.kind() == ValueOrigin::Kind::none ? 1U : 0U;
        log.outOfOrder += (!first && channel <= previous) ? 1U : 0U;
        previous = channel;
        first = false;
    });
}

void inboundWriter(ValueStore& store, std::latch& go, std::uint64_t writes, std::uint64_t seed,
                   std::uint32_t binding, std::vector<std::uint8_t>& wrote, WriterResult& result) {
    std::mt19937_64 random(seed);
    go.arrive_and_wait();
    const AllocationScope scope;
    for (std::uint64_t i = 0; i < writes; ++i) {
        const std::size_t channel = random() % kChannels;
        result.touchedSeenClear +=
            (channel < kTouchedChannels && !store.touched(channel)) ? 1U : 0U;
        store.set(channel, levelValue(random() % (kLevels + 1)), ValueOrigin::inbound(binding));
        wrote.at(channel) = 1;
    }
    result.allocations = scope.allocations();
    result.deallocations = scope.deallocations();
}

void requireCleanWriters(const std::array<WriterResult, 2>& results, std::size_t mainAllocations,
                         const DrainLog& log) {
    CHECK(mainAllocations == 0);
    for (const auto& r : results) {
        CHECK(r.allocations == 0);
        CHECK(r.deallocations == 0);
        CHECK(r.touchedSeenClear == 0);  // a flag main set is never cleared by a writer
    }
    CHECK(log.foreignValues == 0);  // no torn value: every drained value was written
    CHECK(log.badOrigins == 0);
    CHECK(log.outOfOrder == 0);
}

// After join, on recorded results: what the drains reported against what was written.
void requireConsistent(const ValueStore& store, const DrainLog& log,
                       const std::array<std::vector<std::uint8_t>, 3>& written,
                       std::uint64_t maxReports) {
    std::uint64_t reports = 0;
    for (std::size_t c = 0; c < kChannels; ++c) {
        const bool everWritten = written[0][c] != 0 || written[1][c] != 0 || written[2][c] != 0;
        INFO("channel " << c);
        CHECK(everWritten ==
              (log.reports[c] > 0));  // every write sets its bit: reported at least once
        CHECK_FALSE(store.isDirty(c));
        CHECK((!everWritten || log.last[c] == store.value(c)));  // the final value was observed
        reports += log.reports[c];
    }
    CHECK(reports > 0);
    CHECK(reports <= maxReports);  // a bit is reported at most once per set
}

}  // namespace

// TESTING.md §9, row ValueStore: this thread plays the main role (gesture writes, touched flags and
// the frame drain, the thread ARCHITECTURE.md §9.2 assigns the drain to); two threads play
// midi-input.
TEST_CASE("ValueStore concurrent gesture and inbound writers", "[stress][control_engine]") {
    constexpr std::size_t inboundWriters = 2;
    const std::uint64_t writes = stressIterations(300'000);
    const std::uint64_t seed = stressSeed();
    INFO("iterations " << writes << ", MS_STRESS_SEED=" << seed);

    ValueStore store(kChannels);
    DrainLog log;
    std::array<WriterResult, inboundWriters> results;
    std::array<std::vector<std::uint8_t>, inboundWriters + 1>
        written;  // channels each writer wrote
    for (auto& w : written) {
        w.assign(kChannels, 0);
    }
    for (std::size_t c = 0; c < kTouchedChannels; ++c) {
        store.setTouched(c, true);
    }

    std::latch go{inboundWriters + 1};
    std::vector<std::thread> threads;
    threads.reserve(inboundWriters);
    for (std::size_t t = 0; t < inboundWriters; ++t) {
        threads.emplace_back([&, t] {
            inboundWriter(store, go, writes, seed + t + 1, static_cast<std::uint32_t>(t),
                          written.at(t + 1), results.at(t));
        });
    }

    std::mt19937_64 random(seed);
    go.arrive_and_wait();
    std::size_t mainAllocations = 99;
    {
        const AllocationScope scope;
        for (std::uint64_t i = 0; i < writes; ++i) {
            const std::size_t channel = random() % kChannels;
            store.set(channel, levelValue(random() % (kLevels + 1)), ValueOrigin::gesture());
            written.at(0).at(channel) = 1;
            if (i % 16 == 0) {
                drainInto(store, log);
            }
        }
        mainAllocations = scope.allocations();
    }
    for (auto& thread : threads) {
        thread.join();
    }
    drainInto(store, log);  // the frame after the last write

    requireCleanWriters(results, mainAllocations, log);
    requireConsistent(store, log, written, writes * (inboundWriters + 1));
    for (std::size_t c = 0; c < kTouchedChannels; ++c) {
        CHECK(store.touched(c));
    }
    CHECK(store.drainDirty([](std::size_t, double, ValueOrigin) {}) == 0);  // reported once
}
