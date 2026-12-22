// .mm on purpose: a .cpp beside the .mm files makes the target multi-language, and the Xcode
// generator then drops the OBJCXX-only -fobjc-arc flag (the iOS build breaks).
#include "ms/platform_apple/FileExchangeLock.h"

#include <sys/file.h>

#include <cerrno>
#include <fcntl.h>
#include <unistd.h>

namespace ms::platform_apple {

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
    while (::flock(fd_, LOCK_EX) != 0) {
        if (errno != EINTR) {
            return foundation::Error{foundation::ErrorCategory::io,
                                     "platform.exchange_lock.flock_failed",
                                     "cannot lock the exchange folder",
                                     file_.string(),
                                     {}};
        }
    }
    return {};
}

void FileExchangeLock::unlock() {
    if (fd_ >= 0) {
        ::flock(fd_, LOCK_UN);
    }
}

}  // namespace ms::platform_apple
