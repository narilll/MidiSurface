#pragma once

#include "ms/foundation/Result.h"

namespace ms::storage {

// Cross-process mutex around the exchange folder of the AUv3 mode (port; design auv3-design.md §4).
// Held for one sync pass or one guarded save: taken and released inside a single main-thread call,
// never across a return to the run loop. Adapters: platform_apple::FileExchangeLock (flock).
class ExchangeLock {
public:
    ExchangeLock() = default;
    ExchangeLock(const ExchangeLock&) = delete;
    ExchangeLock& operator=(const ExchangeLock&) = delete;
    ExchangeLock(ExchangeLock&&) = delete;
    ExchangeLock& operator=(ExchangeLock&&) = delete;
    virtual ~ExchangeLock() = default;

    [[nodiscard]] virtual foundation::Result<void> lock() = 0;  // blocks until acquired
    virtual void unlock() = 0;
};

// RAII: locks on construction, unlocks on destruction when the lock was acquired.
class ExchangeGuard {
public:
    explicit ExchangeGuard(ExchangeLock& lock) : lock_(lock), status_(lock.lock()) {}
    ~ExchangeGuard() {
        if (status_.ok()) {
            lock_.unlock();
        }
    }
    ExchangeGuard(const ExchangeGuard&) = delete;
    ExchangeGuard& operator=(const ExchangeGuard&) = delete;
    ExchangeGuard(ExchangeGuard&&) = delete;
    ExchangeGuard& operator=(ExchangeGuard&&) = delete;

    [[nodiscard]] bool ok() const { return status_.ok(); }
    [[nodiscard]] const foundation::Error& error() const { return status_.error(); }

private:
    ExchangeLock& lock_;
    foundation::Result<void> status_;
};

}  // namespace ms::storage
