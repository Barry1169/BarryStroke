// Host.cpp
#include "Host.h"
#include "barry/Logger.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

// Debug log. OFF by default, so nobody else's machine ever gets a file written.
// To debug, change the 0 below to 1, rebuild, and NewPlugin.log is written to
// the TEMP folder (Resolve's own folders are usually not writable).
#ifndef OFX_DEBUG_LOG
#define OFX_DEBUG_LOG 0
#endif

namespace {

barry::HostSuites gSuites;

#if OFX_DEBUG_LOG
void logPath(char *buf, size_t size)
{
#if defined(_WIN32)
    const char *dir = std::getenv("TEMP");
    char sep = '\\';
#else
    const char *dir = std::getenv("TMPDIR");
    char sep = '/';
#endif
    if (dir && *dir) {
        // Avoid a doubled separator when the variable already ends with one.
        const size_t len = std::strlen(dir);
        if (len > 0 && (dir[len - 1] == '/' || dir[len - 1] == '\\'))
            sep = '\0';
        if (sep)
            std::snprintf(buf, size, "%s%cNewPlugin.log", dir, sep);
        else
            std::snprintf(buf, size, "%sNewPlugin.log", dir);
    } else {
        std::snprintf(buf, size, "NewPlugin.log");
    }
}

std::string logFilePath()
{
    char path[512];
    logPath(path, sizeof(path));
    return std::string(path);
}
#endif

} // namespace

OfxHost               *gHost       = nullptr;
OfxImageEffectSuiteV1 *gEffectHost = nullptr;
OfxPropertySuiteV1    *gPropHost   = nullptr;
OfxParameterSuiteV1   *gParamHost  = nullptr;

bool loadSuites()
{
    if (gHost == nullptr)
        return false;
    if (!gSuites.fetch(gHost))
        return false;

    // One cast, in one place: the globals above are plugin-local convenience.
    gHost       = const_cast<OfxHost               *>(gSuites.host);
    gEffectHost = const_cast<OfxImageEffectSuiteV1 *>(gSuites.effect);
    gPropHost   = const_cast<OfxPropertySuiteV1    *>(gSuites.props);
    gParamHost  = const_cast<OfxParameterSuiteV1   *>(gSuites.params);
    return true;
}

void logLine(const char *text)
{
#if OFX_DEBUG_LOG
    static const bool configured = [] {
        barry::Logger::instance().setFilePath(logFilePath());
        barry::Logger::instance().setLevel(barry::LogLevel::Verbose);
        return true;
    }();
    (void) configured;
    if (text != nullptr)
        barryLogDebug("%s", text);
#else
    (void) text;
#endif
}
