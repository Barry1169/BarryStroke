// FrameGeometry.h
// ---------------------------------------------------------------------------
// Shared / FrameGeometry.h — the three numbers every render needs.
//
// WHY THIS IS SHARED
//   All three plugins must answer the same questions and got them right in
//   different ways:
//     - render scale, with a guard against zero or nonsense;
//     - the frame size in canonical units, for turning "percent of frame"
//       parameters into pixels;
//     - the source region of definition, which is the real video border.
//
//   The host-dependent lesson already learned in two of the three projects:
//   DaVinci Resolve leaves kOfxImageEffectPropProjectExtent at (0,0) in places,
//   so trusting only it makes every percentage silently become one canonical
//   unit and every shape vanish.  Fall back to the source RoD instead.
//
// USAGE
//   #include "barry/FrameGeometry.h"
//
//   double scale[2];
//   barry::getRenderScale(gSuites.props, inArgs, scale);
//
//   OfxRectD srcRod;
//   const bool haveRod = barry::getSourceRod(gSuites.effect, effect, time, srcRod);
//
//   double extent[2];
//   barry::getFrameExtent(gSuites.effect, gSuites.props, effect, &srcRod, extent);
//
// RULES FOR THIS HEADER
//   - Header-only.
//   - All functions tolerate null suites/handles and return neutral values;
//     they never log an error, because "the host did not tell us" is routine.
//   - RoD values are canonical; image Bounds are pixels.  Do not mix them.
// ---------------------------------------------------------------------------
#pragma once

#include <algorithm>
#include <cmath>

#include "ofxCore.h"
#include "ofxImageEffect.h"
#include "ofxProperty.h"

namespace barry {

/// True when a double rect is a real, finite region.
/// Infinite rects are flagged with kOfxFlagInfiniteMin/Max; treating those as
/// numbers produces absurd values rather than an error.
inline bool finiteRod(const OfxRectD &r) noexcept
{
    return std::isfinite(r.x1) && std::isfinite(r.y1) &&
           std::isfinite(r.x2) && std::isfinite(r.y2) &&
           r.x1 != (double) kOfxFlagInfiniteMin &&
           r.y1 != (double) kOfxFlagInfiniteMin &&
           r.x2 != (double) kOfxFlagInfiniteMax &&
           r.y2 != (double) kOfxFlagInfiniteMax &&
           r.x2 > r.x1 && r.y2 > r.y1;
}

/// Read kOfxImageEffectPropRenderScale.  1.0 means full size; hosts drop below
/// 1 during proxy playback.  Always leaves a usable, positive, finite pair.
inline void getRenderScale(const OfxPropertySuiteV1 *props, OfxPropertySetHandle inArgs,
                           double scale[2]) noexcept
{
    scale[0] = scale[1] = 1.0;
    if (props == nullptr || inArgs == nullptr) {
        return;
    }
    props->propGetDouble(inArgs, kOfxImageEffectPropRenderScale, 0, &scale[0]);
    props->propGetDouble(inArgs, kOfxImageEffectPropRenderScale, 1, &scale[1]);
    if (!(scale[0] > 0.0) || !std::isfinite(scale[0])) {
        scale[0] = 1.0;
    }
    if (!(scale[1] > 0.0) || !std::isfinite(scale[1])) {
        scale[1] = 1.0;
    }
}

/// The source clip's region of definition, in canonical coordinates.
/// This is the actual video/image border; image Bounds can be smaller after a
/// Transform or a cropped fetch and are not a substitute for it.
inline bool getSourceRod(const OfxImageEffectSuiteV1 *fx, OfxImageEffectHandle effect,
                         double time, OfxRectD &rod) noexcept
{
    rod = OfxRectD{ 0.0, 0.0, 0.0, 0.0 };
    if (fx == nullptr || fx->clipGetHandle == nullptr || fx->clipGetRegionOfDefinition == nullptr) {
        return false;
    }
    OfxImageClipHandle source = nullptr;
    if (fx->clipGetHandle(effect, kOfxImageEffectSimpleSourceClipName, &source, nullptr) !=
            kOfxStatOK ||
        source == nullptr) {
        return false;
    }
    if (fx->clipGetRegionOfDefinition(source, time, &rod) != kOfxStatOK) {
        return false;
    }
    return finiteRod(rod);
}

/// Frame size in canonical units: ProjectExtent first, then the source RoD.
///
/// Some hosts leave ProjectExtent at (0,0) — Resolve included — so a plugin
/// that trusts only it treats every "percent of frame" as one canonical unit.
/// Returns 0,0 when nothing usable was found; callers must check before
/// dividing by extent.
inline void getFrameExtent(const OfxImageEffectSuiteV1 *fx, const OfxPropertySuiteV1 *props,
                           OfxImageEffectHandle effect, const OfxRectD *sourceRod,
                           double extent[2]) noexcept
{
    extent[0] = extent[1] = 0.0;
    if (fx == nullptr || props == nullptr) {
        return;
    }

    OfxPropertySetHandle effectProps = nullptr;
    if (fx->getPropertySet(effect, &effectProps) == kOfxStatOK && effectProps != nullptr) {
        double w = 0.0, h = 0.0;
        props->propGetDouble(effectProps, kOfxImageEffectPropProjectExtent, 0, &w);
        props->propGetDouble(effectProps, kOfxImageEffectPropProjectExtent, 1, &h);
        if (w > 0.0 && h > 0.0 && std::isfinite(w) && std::isfinite(h)) {
            extent[0] = w;
            extent[1] = h;
            return;
        }
    }

    if (sourceRod != nullptr && finiteRod(*sourceRod)) {
        extent[0] = sourceRod->x2 - sourceRod->x1;
        extent[1] = sourceRod->y2 - sourceRod->y1;
    }
}

/// Smallest rect containing both.  A non-finite input is ignored.
inline OfxRectD unionRod(const OfxRectD &a, const OfxRectD &b) noexcept
{
    if (!finiteRod(a)) {
        return b;
    }
    if (!finiteRod(b)) {
        return a;
    }
    OfxRectD r;
    r.x1 = std::min(a.x1, b.x1);
    r.y1 = std::min(a.y1, b.y1);
    r.x2 = std::max(a.x2, b.x2);
    r.y2 = std::max(a.y2, b.y2);
    return r;
}

} // namespace barry
