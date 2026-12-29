// Status.h
// ---------------------------------------------------------------------------
// Shared / Status.h — one human-readable name per OFX status code.
//
// WHY THIS IS SHARED
//   Every plugin ends up with a switch like this for its log.  A numeric
//   status in a log file is nearly useless when debugging inside Resolve,
//   where the log file is the only feedback channel.
//
//   Taken from ObjectRemoverPlugin's ofxStatusName(), which was the most
//   complete of the three copies.
//
// USAGE
//   #include "barry/Status.h"
//   barry::statusName(st);          // "Ok", "ErrBadHandle", "Unknown", ...
//
// RULES FOR THIS HEADER
//   - Header-only: no .cpp, so no plugin has to link an extra library.
//   - Include it only from .cpp files, never from another public header,
//     unless that header genuinely returns OfxStatus.
// ---------------------------------------------------------------------------
#pragma once

#include "ofxCore.h"

namespace barry {

inline const char *statusName(OfxStatus status) noexcept
{
    switch (status) {
    case kOfxStatOK:                 return "Ok";
    case kOfxStatFailed:             return "Failed";
    case kOfxStatErrFatal:           return "ErrFatal";
    case kOfxStatErrUnknown:         return "ErrUnknown";
    case kOfxStatErrMissingHostFeature: return "ErrMissingHostFeature";
    case kOfxStatErrUnsupported:     return "ErrUnsupported";
    case kOfxStatErrExists:          return "ErrExists";
    case kOfxStatErrFormat:          return "ErrFormat";
    case kOfxStatErrMemory:          return "ErrMemory";
    case kOfxStatErrBadHandle:       return "ErrBadHandle";
    case kOfxStatErrBadIndex:        return "ErrBadIndex";
    case kOfxStatErrValue:           return "ErrValue";
    case kOfxStatReplyYes:           return "ReplyYes";
    case kOfxStatReplyNo:            return "ReplyNo";
    case kOfxStatReplyDefault:       return "ReplyDefault";
#if defined(kOfxStatUnlicensed)
    // Added after OFX 1.4.  Diagnostic only, so a code an older SDK does not
    // know simply falls through to "Unknown" instead of failing to compile.
    case kOfxStatUnlicensed:         return "Unlicensed";
#endif
#if defined(kOfxStatErrImageFormat)
    case kOfxStatErrImageFormat:     return "ErrImageFormat";
#endif
    default:                         break;
    }
    return "Unknown";
}

} // namespace barry
