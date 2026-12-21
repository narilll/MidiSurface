#include "CountingAllocator.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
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

struct alignas(64) OverAligned {
    std::array<char, 64> bytes;
};

bool isAligned(const void* pointer) {
    return std::bit_cast<std::uintptr_t>(pointer) % alignof(OverAligned) == 0;
}

}  // namespace

TEST_CASE("the counting allocator counts one new", "[unit][foundation]") {
    const AllocationScope scope;
    int* p = new int(3);
    escape(p);
    REQUIRE(scope.allocations() == 1);
    REQUIRE(scope.deallocations() == 0);
    delete p;
    REQUIRE(scope.allocations() == 1);
    REQUIRE(scope.deallocations() == 1);
}

TEST_CASE("the counting allocator counts nothing when nothing is allocated", "[unit][foundation]") {
    const AllocationScope scope;
    int local = 0;
    escape(&local);
    REQUIRE(scope.allocations() == 0);
    REQUIRE(scope.deallocations() == 0);
}

TEST_CASE("the counting allocator counts array new and delete", "[unit][foundation]") {
    const AllocationScope scope;
    auto* p = new char[16];
    escape(p);
    delete[] p;
    REQUIRE(scope.allocations() == 1);
    REQUIRE(scope.deallocations() == 1);
}

TEST_CASE("the counting allocator counts a smart pointer's allocation", "[unit][foundation]") {
    const AllocationScope scope;
    auto p = std::make_unique<int>(1);
    escape(p.get());
    p.reset();
    REQUIRE(scope.allocations() == 1);
    REQUIRE(scope.deallocations() == 1);
}

TEST_CASE("the counting allocator counts the nothrow forms", "[unit][foundation]") {
    const AllocationScope scope;
    auto* single = new (std::nothrow) int(1);
    auto* array = new (std::nothrow) int[4];
    REQUIRE(single != nullptr);
    REQUIRE(array != nullptr);
    escape(single);
    escape(array);
    delete single;
    delete[] array;
    REQUIRE(scope.allocations() == 2);
    REQUIRE(scope.deallocations() == 2);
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
    REQUIRE(isAligned(single));
    REQUIRE(isAligned(array));
    REQUIRE(isAligned(quiet));
    REQUIRE(isAligned(quietArray));
    delete single;
    delete[] array;
    delete quiet;
    delete[] quietArray;
    REQUIRE(scope.allocations() == 4);
    REQUIRE(scope.deallocations() == 4);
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
    REQUIRE(isAligned(aligned));
    ::operator delete(aligned, std::size_t{64}, std::align_val_t{64});
    REQUIRE(scope.allocations() == 3);
    REQUIRE(scope.deallocations() == 3);
}

TEST_CASE("allocation scopes nest", "[unit][foundation]") {
    const AllocationScope outer;
    int* a = new int(1);
    escape(a);
    {
        const AllocationScope inner;
        int* b = new int(2);
        escape(b);
        delete b;
        REQUIRE(inner.allocations() == 1);
        REQUIRE(inner.deallocations() == 1);
    }
    REQUIRE(outer.allocations() == 2);
    REQUIRE(outer.deallocations() == 1);
    delete a;
    REQUIRE(outer.deallocations() == 2);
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
