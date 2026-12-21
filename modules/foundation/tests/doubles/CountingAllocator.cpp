#include "CountingAllocator.h"

#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <thread>

namespace {

// Constant-initialised, so reading them never allocates (the allocator must not recurse).
// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables): the counters are the allocator's
// state
thread_local std::size_t t_allocations = 0;
thread_local std::size_t t_deallocations = 0;
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

// The allocator itself manages memory by hand and moves pointers around its own header word.
// NOLINTBEGIN(cppcoreguidelines-no-malloc,hicpp-no-malloc,cppcoreguidelines-owning-memory,misc-const-correctness,cppcoreguidelines-pro-bounds-pointer-arithmetic,bugprone-multi-level-implicit-pointer-conversion)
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
    constexpr auto kMax = std::numeric_limits<std::size_t>::max();
    if (size > kMax - alignment - sizeof(void*)) {
        return nullptr;  // the block size below would wrap: an allocation failure
    }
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
// NOLINTEND(cppcoreguidelines-no-malloc,hicpp-no-malloc,cppcoreguidelines-owning-memory,misc-const-correctness,cppcoreguidelines-pro-bounds-pointer-arithmetic,bugprone-multi-level-implicit-pointer-conversion)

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
    : allocationsAtStart_(t_allocations), deallocationsAtStart_(t_deallocations),
      thread_(std::this_thread::get_id()) {}

std::size_t AllocationScope::allocations() const noexcept {
    assert(std::this_thread::get_id() == thread_);
    return t_allocations - allocationsAtStart_;
}

std::size_t AllocationScope::deallocations() const noexcept {
    assert(std::this_thread::get_id() == thread_);
    return t_deallocations - deallocationsAtStart_;
}

}  // namespace ms::foundation

// The global replacement functions. Every overload of new and delete is replaced together:
// plain, array, nothrow, over-aligned (the aligned forms do not reach the plain ones).

void* operator new(std::size_t size) { return allocateOrThrow(size); }
void* operator new[](std::size_t size) { return allocateOrThrow(size); }
void* operator new(std::size_t size, [[maybe_unused]] const std::nothrow_t& nothrow) noexcept {
    return allocate(size);
}
void* operator new[](std::size_t size, [[maybe_unused]] const std::nothrow_t& nothrow) noexcept {
    return allocate(size);
}
void* operator new(std::size_t size, std::align_val_t alignment) {
    return allocateAlignedOrThrow(size, alignment);
}
void* operator new[](std::size_t size, std::align_val_t alignment) {
    return allocateAlignedOrThrow(size, alignment);
}
void* operator new(std::size_t size, std::align_val_t alignment,
                   [[maybe_unused]] const std::nothrow_t& nothrow) noexcept {
    return allocateAligned(size, static_cast<std::size_t>(alignment));
}
void* operator new[](std::size_t size, std::align_val_t alignment,
                     [[maybe_unused]] const std::nothrow_t& nothrow) noexcept {
    return allocateAligned(size, static_cast<std::size_t>(alignment));
}

void operator delete(void* pointer) noexcept { release(pointer); }
void operator delete[](void* pointer) noexcept { release(pointer); }
void operator delete(void* pointer, [[maybe_unused]] std::size_t size) noexcept {
    release(pointer);
}
void operator delete[](void* pointer, [[maybe_unused]] std::size_t size) noexcept {
    release(pointer);
}
void operator delete(void* pointer, [[maybe_unused]] const std::nothrow_t& nothrow) noexcept {
    release(pointer);
}
void operator delete[](void* pointer, [[maybe_unused]] const std::nothrow_t& nothrow) noexcept {
    release(pointer);
}
void operator delete(void* pointer, [[maybe_unused]] std::align_val_t alignment) noexcept {
    releaseAligned(pointer);
}
void operator delete[](void* pointer, [[maybe_unused]] std::align_val_t alignment) noexcept {
    releaseAligned(pointer);
}
void operator delete(void* pointer, [[maybe_unused]] std::size_t size,
                     [[maybe_unused]] std::align_val_t alignment) noexcept {
    releaseAligned(pointer);
}
void operator delete[](void* pointer, [[maybe_unused]] std::size_t size,
                       [[maybe_unused]] std::align_val_t alignment) noexcept {
    releaseAligned(pointer);
}
void operator delete(void* pointer, [[maybe_unused]] std::align_val_t alignment,
                     [[maybe_unused]] const std::nothrow_t& nothrow) noexcept {
    releaseAligned(pointer);
}
void operator delete[](void* pointer, [[maybe_unused]] std::align_val_t alignment,
                       [[maybe_unused]] const std::nothrow_t& nothrow) noexcept {
    releaseAligned(pointer);
}
