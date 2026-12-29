// FrameParams.cpp
#include "FrameParams.h"
#include "barry/ParamValues.h"

FrameParams readFrameParams(OfxParamSetHandle ps, double t)
{
    // Every read goes through paramGetValueAtTime at time t. A missing parameter
    // leaves the struct's default in place.
    const barry::ParamValues pv(gParamHost, gPropHost, ps, t);
    FrameParams p;

    p.opacity = pv.realOr("opacity", p.opacity);
    return p;
}
