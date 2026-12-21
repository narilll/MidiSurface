#include "CountingAllocator.h"
#include "StressConfig.h"

#include "ms/foundation/SpscQueue.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <latch>
#include <random>
#include <thread>
#include <vector>

using namespace ms::foundation;

namespace {

constexpr std::size_t kCapacity = 64;  // small: the queue is full and empty often

struct Item {
    std::uint64_t sequence = 0;
    // 16 bytes, copied as a block, which ThreadSanitizer does not see through: the payload checks
    // itself. check is always ~sequence; a torn or stale copy breaks it.
    std::uint64_t check = 0;
};

using Queue = SpscQueue<Item, kCapacity>;

// Everything the two sides record; written by one thread each, read after join.
struct Record {
    std::vector<char> accepted;           // producer: per sequence number, was it pushed
    std::vector<std::uint64_t> consumed;  // consumer: sequence numbers in arrival order
    std::size_t consumedCount = 0;
    std::uint64_t badChecks = 0;
    std::size_t producerAllocations = 99;
    std::size_t producerDeallocations = 99;
    std::size_t consumerAllocations = 99;
    std::size_t consumerDeallocations = 99;
    std::atomic<bool> producerDone{false};
};

void produce(Queue& queue, Record& record, std::uint64_t total, std::uint64_t seed,
             std::latch& go) {
    std::mt19937_64 random(seed);
    go.arrive_and_wait();
    const AllocationScope scope;
    for (std::uint64_t i = 0; i < total; ++i) {
        // now and then a pause lets the consumer drain, otherwise the queue stays full
        if ((random() & 0xFFU) == 0) {
            for (int spin = 0; spin < 200; ++spin) {
                std::this_thread::yield();
            }
        }
        record.accepted.at(i) = queue.tryPush(Item{i, ~i}) ? char{1} : char{0};
    }
    record.producerAllocations = scope.allocations();
    record.producerDeallocations = scope.deallocations();
    record.producerDone.store(true, std::memory_order_release);
}

void take(Record& record, const Item& item) {
    record.badChecks += (item.check == ~item.sequence) ? 0U : 1U;
    record.consumed.at(record.consumedCount++) = item.sequence;
}

void consume(Queue& queue, Record& record, std::latch& go) {
    go.arrive_and_wait();
    const AllocationScope scope;
    for (;;) {
        if (const auto item = queue.tryPop(); item.has_value()) {
            take(record, *item);
        } else if (record.producerDone.load(std::memory_order_acquire)) {
            // everything pushed before the flag is visible now
            const auto last = queue.tryPop();
            if (!last.has_value()) {
                break;
            }
            take(record, *last);
        }
    }
    record.consumerAllocations = scope.allocations();
    record.consumerDeallocations = scope.deallocations();
}

}  // namespace

// TESTING.md §9: one producer, one consumer; the consumed sequence is the produced sequence minus
// the counted drops, in order.
TEST_CASE("SpscQueue hands items from one producer to one consumer in order",
          "[stress][foundation]") {
    const std::uint64_t total = stressIterations(1'000'000);
    const std::uint64_t seed = stressSeed();
    INFO("iterations " << total << ", MS_STRESS_SEED=" << seed);

    Queue queue;
    Record record;
    record.accepted.assign(total, 0);
    record.consumed.assign(total, 0);
    std::latch go{2};
    std::thread producer(produce, std::ref(queue), std::ref(record), total, seed, std::ref(go));
    std::thread consumer(consume, std::ref(queue), std::ref(record), std::ref(go));
    producer.join();
    consumer.join();

    std::uint64_t acceptedCount = 0;
    bool inOrder = true;
    for (std::uint64_t i = 0; i < total; ++i) {
        if (record.accepted.at(i) != 0) {
            inOrder = inOrder && acceptedCount < record.consumedCount &&
                      record.consumed.at(acceptedCount) == i;
            ++acceptedCount;
        }
    }
    REQUIRE(record.badChecks == 0);
    REQUIRE(inOrder);
    REQUIRE(record.consumedCount == acceptedCount);
    REQUIRE(queue.dropped() == total - acceptedCount);
    REQUIRE(record.producerAllocations == 0);
    REQUIRE(record.consumerAllocations == 0);
    REQUIRE(record.producerDeallocations == 0);
    REQUIRE(record.consumerDeallocations == 0);
}
