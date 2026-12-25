// Regions.h
// Shared OFX region calculations for the spatial RoD/RoI actions and Render.
// RoD and RoI values are canonical coordinates; image bounds are pixel
// coordinates. Keeping the stroke reach here prevents the host-visible canvas
// and the renderer from disagreeing about how far an Outside stroke reaches.
#pragma once
#include "FrameParams.h"
#include <algorithm>
#include <cmath>

namespace barrystroke {

inline bool finiteRod(const OfxRectD &r)
{
    return std::isfinite(r.x1) && std::isfinite(r.y1) &&
           std::isfinite(r.x2) && std::isfinite(r.y2) &&
           r.x1 != (double) kOfxFlagInfiniteMin &&
           r.y1 != (double) kOfxFlagInfiniteMin &&
           r.x2 != (double) kOfxFlagInfiniteMax &&
           r.y2 != (double) kOfxFlagInfiniteMax &&
           r.x2 > r.x1 && r.y2 > r.y1;
}

inline bool getSourceRod(OfxImageEffectHandle effect, double time, OfxRectD &rod)
{
    if (!gEffectHost || !gEffectHost->clipGetHandle ||
        !gEffectHost->clipGetRegionOfDefinition)
        return false;

    OfxImageClipHandle source = nullptr;
    if (gEffectHost->clipGetHandle(effect, kOfxImageEffectSimpleSourceClipName,
                                   &source, nullptr) != kOfxStatOK || !source)
        return false;
    if (gEffectHost->clipGetRegionOfDefinition(source, time, &rod) != kOfxStatOK)
        return false;
    return finiteRod(rod);
}

inline void getRenderScale(OfxPropertySetHandle inArgs, double scale[2])
{
    scale[0] = scale[1] = 1.0;
    if (!gPropHost || !inArgs)
        return;
    gPropHost->propGetDouble(inArgs, kOfxImageEffectPropRenderScale, 0, &scale[0]);
    gPropHost->propGetDouble(inArgs, kOfxImageEffectPropRenderScale, 1, &scale[1]);
    if (!(scale[0] > 0.0) || !std::isfinite(scale[0])) scale[0] = 1.0;
    if (!(scale[1] > 0.0) || !std::isfinite(scale[1])) scale[1] = 1.0;
}

// ProjectExtent is the documented source for percentages. Some hosts leave it
// at zero during spatial actions, so use the source RoD's canonical size as a
// fallback rather than silently treating a percent as one canonical unit.
inline void getFrameExtent(OfxImageEffectHandle effect, const OfxRectD *sourceRod,
                           double extent[2])
{
    extent[0] = extent[1] = 0.0;
    if (!gEffectHost || !gPropHost)
        return;

    OfxPropertySetHandle props = nullptr;
    if (gEffectHost->getPropertySet(effect, &props) == kOfxStatOK && props) {
        gPropHost->propGetDouble(props, kOfxImageEffectPropProjectExtent, 0, &extent[0]);
        gPropHost->propGetDouble(props, kOfxImageEffectPropProjectExtent, 1, &extent[1]);
        if (extent[0] > 0.0 && extent[1] > 0.0 &&
            std::isfinite(extent[0]) && std::isfinite(extent[1]))
            return;
    }

    extent[0] = extent[1] = 0.0;
    if (sourceRod && finiteRod(*sourceRod)) {
        extent[0] = sourceRod->x2 - sourceRod->x1;
        extent[1] = sourceRod->y2 - sourceRod->y1;
    }
}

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

inline OfxRectD unionRod(const OfxRectD &a, const OfxRectD &b)
{
    if (!finiteRod(a)) return b;
    if (!finiteRod(b)) return a;
    OfxRectD result;
    result.x1 = std::min(a.x1, b.x1);
    result.y1 = std::min(a.y1, b.y1);
    result.x2 = std::max(a.x2, b.x2);
    result.y2 = std::max(a.y2, b.y2);
    return result;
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
