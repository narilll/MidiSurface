#pragma once

// Counting allocator (TESTING.md §7, "test support"): linking ms_foundation_doubles and using an
// AllocationScope replaces the global operator new and delete of the test executable with
// malloc-based versions that count per thread. The replacement lives in the same translation unit
// as AllocationScope, so an executable gets it exactly when it uses the scope.

#include <cstddef>

namespace ms::foundation {

// Reports the allocations and deallocations made on the constructing thread since its
// construction. Scopes nest; other threads are not seen. A deallocation is counted on the thread
// that calls delete, which need not be the one that allocated. Create and read it on one thread.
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
};

}  // namespace ms::foundation
