#include "CountingAllocator.h"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>

namespace {

// Constant-initialised, so reading them never allocates (the allocator must not recurse).
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): the counters are the allocator's
// state
thread_local std::size_t t_allocations = 0;
thread_local std::size_t t_deallocations = 0;
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

void* allocate(std::size_t size) noexcept {
    void* pointer = std::malloc(size == 0 ? std::size_t{1} : size);
    if (pointer != nullptr) {
        ++t_allocations;
    }
    return pointer;
}

void release(void* pointer) noexcept {
    if (pointer != nullptr) {
        ++t_deallocations;
        std::free(pointer);
    }
}

// Over-aligned blocks: malloc a larger block, align inside it, and keep the malloc pointer in the
// word just before the aligned address. Portable (aligned_alloc is missing on MSVC).
void* allocateAligned(std::size_t size, std::size_t alignment) noexcept {
    void* raw = std::malloc(size + alignment + sizeof(void*));
    if (raw == nullptr) {
        return nullptr;
    }
    const auto base = std::bit_cast<std::uintptr_t>(raw) + sizeof(void*);
    const auto aligned = (base + alignment - 1) / alignment * alignment;
    void* result = std::bit_cast<void*>(aligned);
    std::memcpy(static_cast<std::byte*>(result) - sizeof(void*), &raw, sizeof(void*));
    ++t_allocations;
    return result;
}

void releaseAligned(void* pointer) noexcept {
    if (pointer != nullptr) {
        void* raw = nullptr;
        std::memcpy(&raw, static_cast<std::byte*>(pointer) - sizeof(void*), sizeof(void*));
        ++t_deallocations;
        std::free(raw);
    }
}

// ponytail: the new-handler protocol is not run; a failed allocation throws bad_alloc (or returns
// null for nothrow). Test binaries do not exhaust memory.
void* allocateOrThrow(std::size_t size) {
    void* pointer = allocate(size);
    if (pointer == nullptr) {
        throw std::bad_alloc();
    }
    return pointer;
}

void* allocateAlignedOrThrow(std::size_t size, std::align_val_t alignment) {
    void* pointer = allocateAligned(size, static_cast<std::size_t>(alignment));
    if (pointer == nullptr) {
        throw std::bad_alloc();
    }
    return pointer;
}

}  // namespace

namespace ms::foundation {

AllocationScope::AllocationScope() noexcept
    : allocationsAtStart_(t_allocations), deallocationsAtStart_(t_deallocations) {}

std::size_t AllocationScope::allocations() const noexcept {
    return t_allocations - allocationsAtStart_;
}

std::size_t AllocationScope::deallocations() const noexcept {
    return t_deallocations - deallocationsAtStart_;
}

}  // namespace ms::foundation

// The global replacement functions. Every overload of new and delete is replaced together:
// plain, array, nothrow, over-aligned (the aligned forms do not reach the plain ones).

void* operator new(std::size_t size) { return allocateOrThrow(size); }
void* operator new[](std::size_t size) { return allocateOrThrow(size); }
void* operator new(std::size_t size, const std::nothrow_t&) noexcept { return allocate(size); }
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept { return allocate(size); }
void* operator new(std::size_t size, std::align_val_t alignment) {
    return allocateAlignedOrThrow(size, alignment);
}
void* operator new[](std::size_t size, std::align_val_t alignment) {
    return allocateAlignedOrThrow(size, alignment);
}
void* operator new(std::size_t size, std::align_val_t alignment, const std::nothrow_t&) noexcept {
    return allocateAligned(size, static_cast<std::size_t>(alignment));
}
void* operator new[](std::size_t size, std::align_val_t alignment, const std::nothrow_t&) noexcept {
    return allocateAligned(size, static_cast<std::size_t>(alignment));
}

void operator delete(void* pointer) noexcept { release(pointer); }
void operator delete[](void* pointer) noexcept { release(pointer); }
void operator delete(void* pointer, std::size_t) noexcept { release(pointer); }
void operator delete[](void* pointer, std::size_t) noexcept { release(pointer); }
void operator delete(void* pointer, const std::nothrow_t&) noexcept { release(pointer); }
void operator delete[](void* pointer, const std::nothrow_t&) noexcept { release(pointer); }
void operator delete(void* pointer, std::align_val_t) noexcept { releaseAligned(pointer); }
void operator delete[](void* pointer, std::align_val_t) noexcept { releaseAligned(pointer); }
void operator delete(void* pointer, std::size_t, std::align_val_t) noexcept {
    releaseAligned(pointer);
}
void operator delete[](void* pointer, std::size_t, std::align_val_t) noexcept {
    releaseAligned(pointer);
}
void operator delete(void* pointer, std::align_val_t, const std::nothrow_t&) noexcept {
    releaseAligned(pointer);
}
void operator delete[](void* pointer, std::align_val_t, const std::nothrow_t&) noexcept {
    releaseAligned(pointer);
}
