// Host.cpp
#include "Host.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

// Temporary Resolve diagnostics. The log is written beside the user's temp
// folder rather than to a machine-specific D: path. Restore 0 after diagnosis.
#ifndef OFX_DEBUG_LOG
#define OFX_DEBUG_LOG 1
#endif

OfxHost               *gHost       = nullptr;
OfxImageEffectSuiteV1 *gEffectHost = nullptr;
OfxPropertySuiteV1    *gPropHost   = nullptr;
OfxParameterSuiteV1   *gParamHost  = nullptr;
OfxDrawSuiteV1        *gDrawHost   = nullptr;

#if OFX_DEBUG_LOG
namespace {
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
} // namespace
#endif

void logLine(const char *text)
{
#if OFX_DEBUG_LOG
    char path[512];
    logPath(path, sizeof(path));
    FILE *f = std::fopen(path, "a");
    if (f) {
        std::fprintf(f, "%s\n", text);
        std::fclose(f);
    }
#else
    (void) text;
#endif
}
