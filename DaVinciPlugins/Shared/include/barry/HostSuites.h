// HostSuites.h
// ---------------------------------------------------------------------------
// Shared / HostSuites.h — the host's function tables, fetched once on Load.
//
// WHY THIS IS SHARED
//   All three plugins do exactly this:
//     - OfxSetHost may only STORE the host pointer (ofxCore.h is explicit that
//       no OFX function may be called there);
//     - kOfxActionLoad fetches ImageEffect v1, Property v1 and Parameter v1,
//       and those three are the required set;
//     - anything beyond that is optional and must be tolerated as absent.
//
//   BarryShape/BarryStroke store five globals.  ObjectRemoverPlugin stores a
//   HostBridge singleton.  This is the same thing as one plain struct, which
//   works for both styles: keep it as a struct, or copy it into globals.
//
// USAGE
//   // In OfxSetHost — store only, never call anything:
//   static barry::HostSuites gSuites;
//   static void setHostFunc(OfxHost *host) { gSuites.host = host; }
//
//   // In kOfxActionLoad:
//   if (!gSuites.fetch(gSuites.host))
//       return kOfxStatErrMissingHostFeature;
//
//   // Anywhere later:
//   gSuites.props->propSetString(...);
//
// RULES FOR THIS HEADER
//   - Header-only.
//   - fetch() never returns an error status; it returns false when a REQUIRED
//     suite is missing, which is what the Load action must report.
//   - Never call fetch() (or any OFX function) from setHost.
// ---------------------------------------------------------------------------
#pragma once

#include "ofxCore.h"
#include "ofxImageEffect.h"
#include "ofxInteract.h"
#include "ofxMemory.h"
#include "ofxMessage.h"
#include "ofxMultiThread.h"
#include "ofxParam.h"
#include "ofxProperty.h"
#include "ofxDrawSuite.h"

namespace barry {

struct HostSuites {
    const OfxHost              *host     = nullptr; ///< stored in setHost
    const OfxImageEffectSuiteV1 *effect  = nullptr; ///< REQUIRED
    const OfxPropertySuiteV1    *props   = nullptr; ///< REQUIRED
    const OfxParameterSuiteV1   *params  = nullptr; ///< REQUIRED

    // Optional.  Each may legitimately be null; guard before use.
    const OfxInteractSuiteV1     *interact = nullptr;
    const OfxMessageSuiteV2     *message  = nullptr; ///< v2 preferred
    const OfxMessageSuiteV1     *messageV1 = nullptr; ///< v1 fallback
    const OfxMultiThreadSuiteV1 *threads  = nullptr;
    const OfxMemorySuiteV1      *memory   = nullptr;
    const OfxDrawSuiteV1        *draw     = nullptr;

    /// True when the three required suites are present.
    bool required() const noexcept
    {
        return effect != nullptr && props != nullptr && params != nullptr;
    }

    /// True when nothing has been fetched yet.
    bool empty() const noexcept
    {
        return host == nullptr && !required() && interact == nullptr && message == nullptr &&
               messageV1 == nullptr && threads == nullptr && memory == nullptr && draw == nullptr;
    }

    /// Fetch every suite we know about.  Returns required().
    /// `host` must be the pointer the host handed to setHost.
    bool fetch(const OfxHost *h) noexcept
    {
        host = h;
        if (host == nullptr || host->fetchSuite == nullptr) {
            return false;
        }

        // fetchSuite returns const void*; every suite it hands back is a table
        // of function pointers we need to call through.
        effect = static_cast<const OfxImageEffectSuiteV1 *>(
            host->fetchSuite(host->host, kOfxImageEffectSuite, 1));
        props = static_cast<const OfxPropertySuiteV1 *>(
            host->fetchSuite(host->host, kOfxPropertySuite, 1));
        params = static_cast<const OfxParameterSuiteV1 *>(
            host->fetchSuite(host->host, kOfxParameterSuite, 1));

        // Optional suites: a host that does not offer one simply returns null.
        interact = static_cast<const OfxInteractSuiteV1 *>(
            host->fetchSuite(host->host, kOfxInteractSuite, 1));
        threads = static_cast<const OfxMultiThreadSuiteV1 *>(
            host->fetchSuite(host->host, kOfxMultiThreadSuite, 1));
        memory = static_cast<const OfxMemorySuiteV1 *>(
            host->fetchSuite(host->host, kOfxMemorySuite, 1));
        draw = static_cast<const OfxDrawSuiteV1 *>(
            host->fetchSuite(host->host, kOfxDrawSuite, 1));

        // Message has two versions.  Some hosts expose only v1, so keep both.
        message = static_cast<const OfxMessageSuiteV2 *>(
            host->fetchSuite(host->host, kOfxMessageSuite, 2));
        if (message == nullptr) {
            messageV1 = static_cast<const OfxMessageSuiteV1 *>(
                host->fetchSuite(host->host, kOfxMessageSuite, 1));
        }

        return required();
    }

    /// Drop everything.  For kOfxActionUnload.
    void clear() noexcept
    {
        host = nullptr;
        effect = nullptr;
        props = nullptr;
        params = nullptr;
        interact = nullptr;
        message = nullptr;
        messageV1 = nullptr;
        threads = nullptr;
        memory = nullptr;
        draw = nullptr;
    }
};

} // namespace barry
