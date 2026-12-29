// FrameParams.cpp
#include "FrameParams.h"
#include "barry/ParamValues.h"

// Every plain parameter the render needs, read ONCE per frame into one struct.
//
// The three getDouble/getInt/getRGB helpers that used to live here are
// barry::ParamValues now. The rule that matters is in one place: reads go
// through paramGetValueAtTime, so a keyframed value is honoured here exactly
// as it is in the overlay and the Inspector. A parameter the host does not
// offer leaves the struct's default untouched.
FrameParams readFrameParams(OfxParamSetHandle ps, double t)
{
    FrameParams p;
    const barry::ParamValues pv(gParamHost, gPropHost, ps, t);

    p.strokeW       = pv.realOr("strokeWidth", p.strokeW);
    // strokeAlign order is Inside, Center, Outside. The stroke maths uses
    // 0 Center, 1 Inside, 2 Outside.
    const int align = pv.intOr("strokeAlign", 1);
    p.strokePos     = (align == 0) ? kStrokeInside : (align == 1) ? kStrokeCenter : kStrokeOutside;
    p.strokeOpacity = pv.realOr("strokeOpacity", p.strokeOpacity);
    p.feather       = pv.realOr("feather", p.feather);
    p.blendMode     = pv.intOr("blendMode", p.blendMode);
    p.roundness     = pv.realOr("roundness", p.roundness);
    p.roundImage    = pv.intOr("roundImage", p.roundImage);

    p.strokeStyle   = pv.intOr("strokeStyle", p.strokeStyle);
    p.dashCount     = pv.intOr("dashCount", p.dashCount);
    p.dashRatio     = pv.realOr("dashRatio", p.dashRatio);
    p.dashAngle     = pv.realOr("dashAngle", p.dashAngle);
    p.dashCap       = pv.intOr("dashCap", p.dashCap);

    p.colorMode     = pv.intOr("colorMode", p.colorMode);
    pv.getRGB("strokeColor", p.strokeRGB);
    pv.getRGB("strokeColor2", p.strokeRGB2);
    p.gradAngle     = pv.realOr("gradAngle", p.gradAngle);

    p.glowOn        = pv.intOr("glowOn", p.glowOn);
    p.glowSize      = pv.realOr("glowSize", p.glowSize);
    p.glowIntensity = pv.realOr("glowIntensity", p.glowIntensity);

    return p;
}
