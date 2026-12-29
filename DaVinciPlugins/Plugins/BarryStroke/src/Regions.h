// Regions.h
// BarryStroke's region calculations: the stroke's reach, and the adapters that
// keep Render.cpp and Plugin.cpp calling barrystroke:: by name.
//
// The geometry itself — render scale, the source RoD, the frame extent and the
// rect algebra — is shared and lives in Shared/include/barry/FrameGeometry.h.
// It is the same code with the same two host lessons baked in: never divide by
// a render scale the host did not supply, and never trust ProjectExtent alone
// (Resolve leaves it at zero, which made every percentage become one unit).
//
// These thin barrystroke:: forwards exist so the plugin's call sites and its
// namespace are unchanged. Nothing below is duplicated logic.
#pragma once
#include "FrameParams.h"
#include "barry/FrameGeometry.h"
#include <algorithm>
#include <cmath>

namespace barrystroke {

inline bool finiteRod(const OfxRectD &r)
{
    return barry::finiteRod(r);
}

inline bool getSourceRod(OfxImageEffectHandle effect, double time, OfxRectD &rod)
{
    return barry::getSourceRod(gEffectHost, effect, time, rod);
}

inline void getRenderScale(OfxPropertySetHandle inArgs, double scale[2])
{
    barry::getRenderScale(gPropHost, inArgs, scale);
}

// ProjectExtent is the documented source for percentages. Some hosts leave it
// at zero during spatial actions, so barry::getFrameExtent falls back to the
// source RoD's canonical size rather than treating a percent as one unit.
inline void getFrameExtent(OfxImageEffectHandle effect, const OfxRectD *sourceRod,
                           double extent[2])
{
    barry::getFrameExtent(gEffectHost, gPropHost, effect, sourceRod, extent);
}

inline OfxRectD unionRod(const OfxRectD &a, const OfxRectD &b)
{
    return barry::unionRod(a, b);
}

// ---------------------------------------------------------------------------
// Everything below is BarryStroke's own: how far the stroke and its glow reach
// beyond the reference outline. RoD and RoI values are canonical coordinates;
// image bounds are pixel coordinates.
// ---------------------------------------------------------------------------

struct StrokeMetrics {
    double width;
    double softness;
    double glow;
};

inline StrokeMetrics strokeMetrics(const FrameParams &fp, const double extent[2],
                                   const double renderScale[2])
{
    const double percentScale = (extent[1] > 0.0) ? extent[1] / 100.0 : 1.0;
    StrokeMetrics m;
    m.width = fp.strokeW * percentScale;
    const double feather = fp.feather * percentScale;
    m.glow = fp.glowOn ? fp.glowSize * percentScale : 0.0;
    // Render.cpp uses the same minimum one-pixel softness in both axes.
    m.softness = std::max(feather, 1.0 / renderScale[0]);
    return m;
}

// Distance outside the reference outline needed by the stroke and its glow.
// This is deliberately based on strokeCentre(), rather than strokeBand():
// Inside has an outward reach of only softness/glow, while Outside reaches a
// full stroke width beyond the outline.
inline double outwardReach(const StrokeMetrics &m, int strokePos)
{
    if (m.width <= 0.0)
        return 0.0;
    const double centre = strokeCentre(m.width, strokePos);
    return std::max(0.0, -centre + m.width * 0.5 + m.softness * 0.5 + m.glow);
}

inline OfxRectD outputRod(const OfxRectD &sourceRod, const FrameParams &fp,
                          const double extent[2], const double renderScale[2])
{
    if (!finiteRod(sourceRod))
        return sourceRod;
    const StrokeMetrics m = strokeMetrics(fp, extent, renderScale);
    const double reach = outwardReach(m, fp.strokePos);
    if (reach <= 0.0)
        return sourceRod;

    OfxRectD rod = sourceRod;
    rod.x1 -= reach;
    rod.y1 -= reach;
    rod.x2 += reach;
    rod.y2 += reach;
    return rod;
}

} // namespace barrystroke
