#pragma once

// Counting allocator (TESTING.md §7, "test support"). The object file of this header's .cpp defines
// the global operator new and operator delete (plain, array, nothrow, over-aligned and sized forms,
// malloc-based) and counts per thread. It is the only object file of ms_foundation_doubles, and
// every executable references operator new, so EVERY test executable that links the library runs
// on the replacement, whether or not it uses AllocationScope. Cost: an over-aligned block is a
// larger malloc block, so AddressSanitizer loses up to the alignment in overflow precision behind
// such a block.
//
// What a zero count proves: the scope counts calls of operator new and operator delete made on its
// own thread. malloc and its relatives, platform allocators and other threads are outside it.

#include <cstddef>
#include <thread>

namespace ms::foundation {

// Reports the allocations and deallocations made on the constructing thread since its
// construction. Scopes nest; other threads are not seen. A deallocation is counted on the thread
// that calls delete, which need not be the one that allocated. It is created and read on one
// thread, which allocations() and deallocations() assert.
class AllocationScope {
public:
    AllocationScope() noexcept;
    AllocationScope(const AllocationScope&) = delete;
    AllocationScope& operator=(const AllocationScope&) = delete;
    AllocationScope(AllocationScope&&) = delete;
    AllocationScope& operator=(AllocationScope&&) = delete;
    ~AllocationScope() = default;

    [[nodiscard]] std::size_t allocations() const noexcept;
    [[nodiscard]] std::size_t deallocations() const noexcept;

private:
    std::size_t allocationsAtStart_;
    std::size_t deallocationsAtStart_;
    [[maybe_unused]] std::thread::id thread_;
};

}  // namespace ms::foundation
