#pragma once

#include <string_view>

namespace ms::foundation {

// Every level is listed in tests/contract/LoggerContract.h; extend it with a new level.
enum class LogLevel { debug, info, warning, error };

// Developer log (ARCHITECTURE.md §7.3). Never called from the MIDI input thread.
class Logger {
public:
    Logger() = default;
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;
    Logger(Logger&&) = delete;
    Logger& operator=(Logger&&) = delete;
    virtual ~Logger() = default;

    // Thread: main, io-worker. Must not throw.
    virtual void log(LogLevel level, std::string_view message) = 0;
};

}  // namespace ms::foundation
