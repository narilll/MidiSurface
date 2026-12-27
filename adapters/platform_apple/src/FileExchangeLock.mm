// .mm on purpose: a .cpp beside the .mm files makes the target multi-language, and the Xcode
// generator then drops the OBJCXX-only -fobjc-arc flag (the iOS build breaks).
#include "ms/platform_apple/FileExchangeLock.h"

#include <sys/file.h>

#include <cerrno>
#include <chrono>
#include <fcntl.h>
#include <unistd.h>

namespace ms::platform_apple {

namespace {
// A deadline, not a count of attempts: usleep oversleeps on a loaded machine (CI saw 100 x 10 ms
// take 5 s).
constexpr auto kWait = std::chrono::seconds(1);
constexpr useconds_t kPauseMicros = 10000;
}  // namespace

FileExchangeLock::FileExchangeLock(const std::filesystem::path& file) : file_(file) {
    std::error_code ignore;
    std::filesystem::create_directories(file.parent_path(), ignore);
    fd_ = ::open(file.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0644);
}

FileExchangeLock::~FileExchangeLock() {
    if (fd_ >= 0) {
        ::close(fd_);  // also drops the flock
    }
}

foundation::Result<void> FileExchangeLock::lock() {
    if (fd_ < 0) {
        return foundation::Error{foundation::ErrorCategory::io,
                                 "platform.exchange_lock.open_failed",
                                 "cannot open the exchange lock file",
                                 file_.string(),
                                 {}};
    }
    // Bounded: a holder that is suspended mid-pass must not hang the main thread (suspend()).
    const auto deadline = std::chrono::steady_clock::now() + kWait;
    while (true) {
        if (::flock(fd_, LOCK_EX | LOCK_NB) == 0) {
            return {};
        }
        if ((errno != EWOULDBLOCK && errno != EINTR) ||
            std::chrono::steady_clock::now() >= deadline) {
            break;
        }
        ::usleep(kPauseMicros);
    }
    return foundation::Error{foundation::ErrorCategory::io,
                             "platform.exchange_lock.unavailable",
                             "the exchange folder is locked by another process or cannot be locked",
                             file_.string(),
                             {}};
}

void FileExchangeLock::unlock() {
    if (fd_ >= 0) {
        ::flock(fd_, LOCK_UN);
    }
}

}  // namespace ms::platform_apple
