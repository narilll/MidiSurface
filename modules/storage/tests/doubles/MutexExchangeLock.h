#pragma once

#include "ms/storage/ExchangeLock.h"

#include <mutex>

namespace ms::storage {

// In-process ExchangeLock for tests; also counts how often it was taken.
class MutexExchangeLock final : public ExchangeLock {
public:
    [[nodiscard]] foundation::Result<void> lock() override {
        mutex_.lock();
        ++taken;
        held = true;
        return {};
    }
    void unlock() override {
        held = false;
        mutex_.unlock();
    }

    int taken = 0;
    bool held = false;

private:
    std::mutex mutex_;
};

}  // namespace ms::storage
