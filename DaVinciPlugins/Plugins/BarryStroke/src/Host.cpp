// Host.cpp
#include "Host.h"
#include "barry/Logger.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

barry::HostSuites gSuites;

// TEMP on Windows / TMPDIR elsewhere, falling back to the working folder.
// The folder and the file name are plugin-specific, so this stays here; only
// the writing itself is shared.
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
        const size_t len = std::strlen(dir);
        if (len > 0 && (dir[len - 1] == '/' || dir[len - 1] == '\\'))
            sep = '\0';
        if (sep)
            std::snprintf(buf, size, "%s%cBarryStroke.log", dir, sep);
        else
            std::snprintf(buf, size, "%sBarryStroke.log", dir);
    } else {
        std::snprintf(buf, size, "BarryStroke.log");
    }
}

std::string logFilePath()
{
    char path[512];
    logPath(path, sizeof(path));
    return std::string(path);
}

} // namespace

OfxHost               *gHost       = nullptr;
OfxImageEffectSuiteV1 *gEffectHost = nullptr;
OfxPropertySuiteV1    *gPropHost   = nullptr;
OfxParameterSuiteV1   *gParamHost  = nullptr;
OfxDrawSuiteV1        *gDrawHost   = nullptr;

bool loadSuites()
{
    if (gHost == nullptr)
        return false;
    if (!gSuites.fetch(gHost))
        return false;

    // The suites are genuinely const; the globals above are a plugin-local
    // convenience for call sites that predate the shared layer. One cast, in
    // one place, rather than one per call site.
    gHost       = const_cast<OfxHost               *>(gSuites.host);
    gEffectHost = const_cast<OfxImageEffectSuiteV1 *>(gSuites.effect);
    gPropHost   = const_cast<OfxPropertySuiteV1    *>(gSuites.props);
    gParamHost  = const_cast<OfxParameterSuiteV1   *>(gSuites.params);
    gDrawHost   = const_cast<OfxDrawSuiteV1        *>(gSuites.draw);
    return true;
}

void logLine(const char *text)
{
    // Configured on first use, because logLine is called from OfxGetPlugin and
    // OfxGetNumberOfPlugins, which can run before kOfxActionLoad. A function
    // local static is initialised once and thread-safely.
    static const bool configured = [] {
        barry::Logger::instance().setFilePath(logFilePath());
        // BarryStroke has always logged by default. The note in Plugin.cpp
        // calls this temporary Resolve diagnostics; keep the behaviour rather
        // than silently turning the log off.
        barry::Logger::instance().setLevel(barry::LogLevel::Verbose);
        return true;
    }();
    (void) configured;

    if (text != nullptr)
        barryLogDebug("%s", text);
}
