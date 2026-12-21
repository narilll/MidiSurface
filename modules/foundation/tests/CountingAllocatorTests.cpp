#include "CountingAllocator.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <new>
#include <thread>

using ms::foundation::AllocationScope;

// These tests call the raw allocation functions on purpose: that is what is under test.
// NOLINTBEGIN(cppcoreguidelines-owning-memory,cppcoreguidelines-avoid-c-arrays,modernize-avoid-c-arrays)
namespace {

// The compiler may drop a new/delete pair whose pointer is never used; an atomic store of the
// pointer makes the allocation observable.
void escape(void* pointer) {
    static std::atomic<void*> sink{nullptr};
    sink.store(pointer, std::memory_order_relaxed);
}

struct Counts {
    std::size_t allocations;
    std::size_t deallocations;
};

// Read before asserting: the assertion macros (and a reporter under -s) may allocate.
Counts counts(const AllocationScope& scope) { return {scope.allocations(), scope.deallocations()}; }

struct alignas(64) OverAligned {
    std::array<char, 64> bytes;
};

bool isAligned(const void* pointer) {
    return std::bit_cast<std::uintptr_t>(pointer) % alignof(OverAligned) == 0;
}

}  // namespace

// Each case reads every count it needs into locals first and asserts after the last read: the
// assertion macros (and a reporter under -s) allocate on this thread, inside the scope.

TEST_CASE("the counting allocator counts one new", "[unit][foundation]") {
    const AllocationScope scope;
    int* p = new int(3);
    escape(p);
    const auto afterNew = counts(scope);
    delete p;
    const auto afterDelete = counts(scope);
    REQUIRE(afterNew.allocations == 1);
    REQUIRE(afterNew.deallocations == 0);
    REQUIRE(afterDelete.allocations == 1);
    REQUIRE(afterDelete.deallocations == 1);
}

TEST_CASE("the counting allocator counts nothing when nothing is allocated", "[unit][foundation]") {
    const AllocationScope scope;
    int local = 0;
    escape(&local);
    const auto c = counts(scope);
    REQUIRE(c.allocations == 0);
    REQUIRE(c.deallocations == 0);
}

TEST_CASE("the counting allocator counts array new and delete", "[unit][foundation]") {
    const AllocationScope scope;
    auto* p = new char[16];
    escape(p);
    delete[] p;
    const auto c = counts(scope);
    REQUIRE(c.allocations == 1);
    REQUIRE(c.deallocations == 1);
}

TEST_CASE("the counting allocator counts a smart pointer's allocation", "[unit][foundation]") {
    const AllocationScope scope;
    auto p = std::make_unique<int>(1);
    escape(p.get());
    p.reset();
    const auto c = counts(scope);
    REQUIRE(c.allocations == 1);
    REQUIRE(c.deallocations == 1);
}

TEST_CASE("the counting allocator counts the nothrow forms", "[unit][foundation]") {
    const AllocationScope scope;
    auto* single = new (std::nothrow) int(1);
    auto* array = new (std::nothrow) int[4];
    const bool allocated = single != nullptr && array != nullptr;
    escape(single);
    escape(array);
    delete single;
    delete[] array;
    const auto c = counts(scope);
    REQUIRE(allocated);
    REQUIRE(c.allocations == 2);
    REQUIRE(c.deallocations == 2);
}

TEST_CASE("the counting allocator counts over-aligned new and keeps the alignment",
          "[unit][foundation]") {
    const AllocationScope scope;
    auto* single = new OverAligned;
    auto* array = new OverAligned[2];
    auto* quiet = new (std::nothrow) OverAligned;
    auto* quietArray = new (std::nothrow) OverAligned[2];
    escape(single);
    escape(array);
    escape(quiet);
    escape(quietArray);
    const bool aligned =
        isAligned(single) && isAligned(array) && isAligned(quiet) && isAligned(quietArray);
    delete single;
    delete[] array;
    delete quiet;
    delete[] quietArray;
    const auto c = counts(scope);
    REQUIRE(aligned);
    REQUIRE(c.allocations == 4);
    REQUIRE(c.deallocations == 4);
}

TEST_CASE("the counting allocator counts the sized delete forms", "[unit][foundation]") {
    const AllocationScope scope;
    void* raw = ::operator new(24);
    escape(raw);
    ::operator delete(raw, std::size_t{24});
    void* rawArray = ::operator new[](24);
    escape(rawArray);
    ::operator delete[](rawArray, std::size_t{24});
    void* aligned = ::operator new(64, std::align_val_t{64});
    escape(aligned);
    const bool isAlignedBlock = isAligned(aligned);
    ::operator delete(aligned, std::size_t{64}, std::align_val_t{64});
    const auto c = counts(scope);
    REQUIRE(isAlignedBlock);
    REQUIRE(c.allocations == 3);
    REQUIRE(c.deallocations == 3);
}

TEST_CASE("an over-aligned size that would wrap is an allocation failure", "[unit][foundation]") {
    const AllocationScope scope;
    void* p = ::operator new(std::numeric_limits<std::size_t>::max() - 8, std::align_val_t{64},
                             std::nothrow);
    const auto c = counts(scope);
    REQUIRE(p == nullptr);
    REQUIRE(c.allocations == 0);
}

TEST_CASE("allocation scopes nest", "[unit][foundation]") {
    const AllocationScope outer;
    int* a = new int(1);
    escape(a);
    Counts innerCounts{};
    {
        const AllocationScope inner;
        int* b = new int(2);
        escape(b);
        delete b;
        innerCounts = counts(inner);
    }
    const auto outerBefore = counts(outer);
    delete a;
    const auto outerAfter = counts(outer);
    REQUIRE(innerCounts.allocations == 1);
    REQUIRE(innerCounts.deallocations == 1);
    REQUIRE(outerBefore.allocations == 2);
    REQUIRE(outerBefore.deallocations == 1);
    REQUIRE(outerAfter.deallocations == 2);
}

TEST_CASE("the counting allocator sees only its own thread", "[unit][foundation]") {
    std::atomic<bool> go{false};
    std::atomic<bool> finished{false};
    std::size_t seenOnWorker = 99;
    std::thread worker([&] {
        while (!go.load()) {
            std::this_thread::yield();
        }
        const AllocationScope own;
        int* p = new int(1);
        escape(p);
        delete p;
        seenOnWorker = own.allocations();
        finished.store(true);
    });
    const AllocationScope scope;  // after the thread exists, whose creation allocates on this one
    go.store(true);
    while (!finished.load()) {
        std::this_thread::yield();
    }
    const auto seenOnMain = scope.allocations();
    worker.join();
    REQUIRE(seenOnWorker == 1);
    REQUIRE(seenOnMain == 0);
}
// NOLINTEND(cppcoreguidelines-owning-memory,cppcoreguidelines-avoid-c-arrays,modernize-avoid-c-arrays)
