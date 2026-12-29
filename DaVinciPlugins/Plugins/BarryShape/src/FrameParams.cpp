// FrameParams.cpp
#include "FrameParams.h"
#include "barry/ParamValues.h"

FrameParams readFrameParams(OfxParamSetHandle ps, double t)
{
    // Every read goes through one ParamValues at time t (always paramGetValueAtTime).
    // A missing parameter leaves the struct's default in place.
    const barry::ParamValues pv(gParamHost, gPropHost, ps, t);
    FrameParams p;

    p.fillOn     = pv.intOr("fillOn", p.fillOn);
    p.fillType   = pv.intOr("fillType", p.fillType);
    // "Transparent background" checkbox
    const int bgT = pv.intOr("bgTransparent", 0);
    p.bgMode = bgT ? 1 : 0;
    pv.getRGB("fillColor", p.fillRGB);
    pv.getRGB("fillColor2", p.fill2RGB);
    p.gradAngle  = pv.realOr("gradAngle", p.gradAngle);
    p.opacity    = pv.realOr("shapeOpacity", p.opacity);

    p.strokeOn   = pv.intOr("strokeOn", p.strokeOn);
    p.strokeW    = pv.realOr("strokeWidth", p.strokeW);
    pv.getRGB("strokeColor", p.strokeRGB);
    p.strokeOpacity = pv.realOr("strokeOpacity", p.strokeOpacity);
    // strokeAlign order is Inside, Center, Outside. The stroke maths uses 0 Center, 1 Inside, 2 Outside.
    const int align = pv.intOr("strokeAlign", 1);
    p.strokePos = (align == 0) ? 1 : (align == 1) ? 0 : 2;

    p.feather    = pv.realOr("feather", p.feather);
    p.offX       = pv.realOr("offsetX", p.offX);
    p.offY       = pv.realOr("offsetY", p.offY);
    p.scalePct   = pv.realOr("shapeScale", p.scalePct);
    p.rotDeg     = pv.realOr("shapeRotation", p.rotDeg);
    p.cornerPct  = pv.realOr("cornerRadius", p.cornerPct);
    p.cornerSmooth = pv.realOr("cornerSmoothing", p.cornerSmooth);

    p.viewMode   = pv.intOr("viewMode", p.viewMode);
    p.invertMask = pv.intOr("invertMask", p.invertMask);
    // The checkboxes switch whole features off.
    if (!p.fillOn)   p.fillType = kFillNone;
    if (!p.strokeOn) p.strokeW = 0.0;
    return p;
}
