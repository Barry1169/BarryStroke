// Logger.h
// ---------------------------------------------------------------------------
// Shared / Logger.h — thread-safe text log for a plugin running inside a host.
//
// WHY THIS IS SHARED
//   You cannot attach a debugger to a plugin inside DaVinci Resolve.  Every
//   plugin here already writes a log file; ObjectRemoverPlugin has the good
//   version (levels, timestamps, action trace), BarryShape/BarryStroke have a
//   single logLine() with no levels.  This is that good version, with the
//   plugin-specific bits removed.
//
// USAGE
//   #include "barry/Logger.h"
//
//   barry::Logger::instance().setFilePath("C:/temp/MyPlugin.log");  // "" = off
//   barry::Logger::instance().setLevel(barry::LogLevel::Verbose);
//   barry::logVerbose("render window %d,%d,%d,%d", x1, y1, x2, y2);
//
//   // One-off convenience macros, matching the AIBGR_LOG* style:
//   barry::logError("clipGetImage failed: %s", barry::statusName(st));
//
// DESIGN NOTES
//   - Header-only.  A function-local static is one instance across the whole
//     .ofx, and C++11 guarantees its initialisation is thread-safe, which
//     matters because a host may create instances on several threads.
//   - The file is opened, written and closed per line.  Slower, but nothing
//     is lost if the host dies mid-render, and no handle is left open that a
//     plugin reload could lock.
//   - Nothing here throws and nothing calls back into the host.
// ---------------------------------------------------------------------------
#pragma once

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <mutex>
#include <string>

namespace barry {

enum class LogLevel : int {
    Off     = 0,   ///< logging disabled
    Error   = 1,   ///< something the user must know about
    Info    = 2,   ///< lifecycle: load, describe, create, destroy
    Verbose = 3    ///< per-frame detail; use sparingly on the render path
};

class Logger {
public:
    static Logger &instance() noexcept
    {
        static Logger logger;
        return logger;
    }

    // --- configuration -----------------------------------------------------
    void setLevel(LogLevel level) noexcept
    {
        std::lock_guard<std::mutex> lock(mutex_);
        level_ = level;
    }

    LogLevel level() const noexcept
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return level_;
    }

    /// Empty path disables file output entirely (the safe release default).
    void setFilePath(const std::string &utf8Path) noexcept
    {
        std::lock_guard<std::mutex> lock(mutex_);
        path_ = utf8Path;
    }

    std::string filePath() const noexcept
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return path_;
    }

    void setTraceActions(bool enabled) noexcept
    {
        std::lock_guard<std::mutex> lock(mutex_);
        traceActions_ = enabled;
    }

    bool traceActions() const noexcept
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return traceActions_;
    }

    /// Prefix stamped on every line, e.g. an instance pointer, so interleaved
    /// instances can be told apart in one file.
    void setContext(const std::string &context) noexcept
    {
        std::lock_guard<std::mutex> lock(mutex_);
        context_ = context;
    }

    // --- writing -----------------------------------------------------------
    bool enabled(LogLevel level) const noexcept
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return level != LogLevel::Off && static_cast<int>(level) <= static_cast<int>(level_);
    }

    /// Record that the host sent an action.  The single most useful line when
    /// a plugin appears to "do nothing".
    void traceAction(const char *action) noexcept
    {
        if (action == nullptr || !enabled(LogLevel::Verbose)) {
            return;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        if (!traceActions_) {
            return;
        }
        appendLineLocked("action  " + std::string(action));
    }

    void write(LogLevel level, const std::string &message) noexcept
    {
        if (message.empty() || !enabled(level)) {
            return;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        if (static_cast<int>(level) > static_cast<int>(level_)) {
            return;
        }
        appendLineLocked(std::string(tag(level)) + "  " + message);
    }

    void writev(LogLevel level, const char *fmt, va_list args) noexcept
    {
        if (fmt == nullptr || !enabled(level)) {
            return;
        }
        char stack[2048];
        va_list copy;
        va_copy(copy, args);
        const int needed = std::vsnprintf(stack, sizeof(stack), fmt, copy);
        va_end(copy);
        if (needed <= 0) {
            return;
        }
        if (static_cast<std::size_t>(needed) < sizeof(stack)) {
            write(level, std::string(stack, static_cast<std::size_t>(needed)));
            return;
        }
        std::string heap(static_cast<std::size_t>(needed) + 1, '\0');
        va_list copy2;
        va_copy(copy2, args);
        std::vsnprintf(&heap[0], heap.size(), fmt, copy2);
        va_end(copy2);
        heap.resize(static_cast<std::size_t>(needed));
        write(level, heap);
    }

    void writef(LogLevel level, const char *fmt, ...) noexcept
#if defined(__GNUC__) || defined(__clang__)
        __attribute__((format(printf, 3, 4)))
#endif
        ;

    std::uint64_t lineCount() const noexcept
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return lineCount_;
    }

private:
    Logger() noexcept = default;
    ~Logger() = default;
    Logger(const Logger &) = delete;
    Logger &operator=(const Logger &) = delete;

    static const char *tag(LogLevel level) noexcept
    {
        switch (level) {
        case LogLevel::Off:     return "     ";
        case LogLevel::Error:   return "ERROR";
        case LogLevel::Info:    return "INFO ";
        case LogLevel::Verbose: return "VERB ";
        }
        return "?????";
    }

    static std::string timeStamp() noexcept
    {
        const std::time_t now = std::time(nullptr);
        std::tm tm{};
#if defined(_WIN32)
        ::localtime_s(&tm, &now);
#else
        ::localtime_r(&now, &tm);
#endif
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", tm.tm_hour, tm.tm_min, tm.tm_sec);
        return std::string(buf);
    }

    /// Caller holds mutex_.
    void appendLineLocked(const std::string &message) noexcept
    {
        if (path_.empty()) {
            return;
        }
        FILE *f = std::fopen(path_.c_str(), "a");
        if (f == nullptr) {
            return;
        }
        std::string line = timeStamp();
        if (!context_.empty()) {
            line += "  [";
            line += context_;
            line += "]";
        }
        line += "  ";
        line += message;
        std::fprintf(f, "%s\n", line.c_str());
        std::fclose(f);
        ++lineCount_;
    }

    mutable std::mutex mutex_;
    std::string path_;
    std::string context_;
    LogLevel level_ = LogLevel::Error;
    bool traceActions_ = true;
    std::uint64_t lineCount_ = 0;
};

inline void Logger::writef(LogLevel level, const char *fmt, ...) noexcept
{
    va_list args;
    va_start(args, fmt);
    writev(level, fmt, args);
    va_end(args);
}

// --- one-off convenience macros -------------------------------------------
// Names are lowercase with no plugin prefix: the call site says what it is.
// All expand to Logger::instance(), so no plugin needs a global log object.

#define barryLogError(...)   ::barry::Logger::instance().writef(::barry::LogLevel::Error,   __VA_ARGS__)
#define barryLogInfo(...)    ::barry::Logger::instance().writef(::barry::LogLevel::Info,    __VA_ARGS__)
#define barryLogVerbose(...) ::barry::Logger::instance().writef(::barry::LogLevel::Verbose, __VA_ARGS__)

// "debug" at call sites that mean developer diagnostics rather than something
// an artist would want in a shipped log.
#define barryLogDebug(...)   ::barry::Logger::instance().writef(::barry::LogLevel::Verbose, __VA_ARGS__)

} // namespace barry
