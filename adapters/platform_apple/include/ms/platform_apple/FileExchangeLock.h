#pragma once

#include "ms/storage/ExchangeLock.h"

#include <filesystem>

namespace ms::platform_apple {

// ExchangeLock over flock(LOCK_EX) on one file (design auv3-design.md §4). One descriptor per
// instance, so two instances (also in one process) exclude each other. The file's directory is
// created. Thread: main.
class FileExchangeLock final : public storage::ExchangeLock {
public:
    explicit FileExchangeLock(const std::filesystem::path& file);
    ~FileExchangeLock() override;

    [[nodiscard]] foundation::Result<void> lock() override;
    void unlock() override;

private:
    int fd_ = -1;
    std::filesystem::path file_;
};

}  // namespace ms::platform_apple
