// Inspector.cpp
#include "Inspector.h"
#include "barry/ParamDefs.h"
#include "barry/ParamValues.h"
#include <cstdio>
#include <string>

std::string gVisSig;

// ---------------------------------------------------------------------------
// Visibility rules. ONE table: "this parameter is visible when ...".
// To hide or show a new control, add one row.
//
// The define* helpers and the typed parameter reads are shared now; the table
// below and the signature that keeps the Inspector from being rearranged on
// every event are BarryStroke's own.
// ---------------------------------------------------------------------------
namespace {

struct UiState {
    bool isDashed;
    bool isGradient;
    bool glowOn;
    bool rounding;
};

struct Rule {
    const char *param;
    bool (*visible)(const UiState &);
};

const Rule kRules[] = {
    { "dashCount",     [](const UiState &s) { return s.isDashed; } },
    { "dashRatio",     [](const UiState &s) { return s.isDashed; } },
    { "dashAngle",     [](const UiState &s) { return s.isDashed; } },
    { "dashCap",       [](const UiState &s) { return s.isDashed; } },
    { "strokeColor2",  [](const UiState &s) { return s.isGradient; } },
    { "gradAngle",     [](const UiState &s) { return s.isGradient; } },
    { "glowSize",      [](const UiState &s) { return s.glowOn; } },
    { "glowIntensity", [](const UiState &s) { return s.glowOn; } },
    // "Round the image too" does nothing until there is a rounded outline to
    // cut to, so it stays hidden while Roundness is 0. A tick that can be
    // switched on with no visible effect reads as a broken control.
    { "roundImage",    [](const UiState &s) { return s.rounding; } },
};

UiState readUiState(OfxParamSetHandle ps)
{
    // Time 0.0, exactly as before: visibility follows the current checkbox
    // values, not a keyframed value at whatever frame is being rendered.
    const barry::ParamValues pv(gParamHost, gPropHost, ps, 0.0);
    UiState s;
    s.isDashed   = pv.boolOr("strokeStyle", false);
    s.isGradient = pv.intOr("colorMode", 0) == 1;
    s.glowOn     = pv.boolOr("glowOn", false);
    s.rounding   = pv.realOr("roundness", 0.0) > 0.0;
    return s;
}

} // namespace

void applyVisibility(OfxParamSetHandle paramSet)
{
    const UiState s = readUiState(paramSet);
    for (const Rule &r : kRules)
        barry::setParamHidden(gParamHost, gPropHost, paramSet, r.param, !r.visible(s));
}

void setGroupOpen(OfxParamSetHandle paramSet, const char *name, bool open)
{
    barry::setGroupOpen(gParamHost, gPropHost, paramSet, name, open);
}

void syncVisibility(OfxParamSetHandle paramSet, const void *instKey)
{
    const UiState s = readUiState(paramSet);
    std::string sig = std::to_string((unsigned long long)(size_t) instKey) + "|"
                    + (s.isDashed ? "D" : "d")
                    + (s.isGradient ? "G" : "g")
                    + (s.glowOn ? "L" : "l")
                    + (s.rounding ? "R" : "r");
    if (sig == gVisSig)
        return;
    gVisSig = sig;
    applyVisibility(paramSet);
}

// ---------------------------------------------------------------------------
// DescribeInContext. Inspector order, top to bottom: Stroke only.
// The stroke follows the input's alpha edge automatically; no shape to set up.
//
// Every parameter below is defined by one barry::ParamDefs call. The call
// order IS the Inspector order, and each script name is saved-project ABI:
// never rename one, and add new controls at the end of their section.
// ---------------------------------------------------------------------------
OfxStatus describeInContext(OfxImageEffectHandle effect, OfxPropertySetHandle /*inArgs*/)
{
    if (!gEffectHost || !gPropHost || !gParamHost)
        return kOfxStatErrMissingHostFeature;

    OfxPropertySetHandle clipProps;

    // The output clip: we produce RGBA.
    gEffectHost->clipDefine(effect, kOfxImageEffectOutputClipName, &clipProps);
    gPropHost->propSetString(clipProps, kOfxImageEffectPropSupportedComponents, 0, kOfxImageComponentRGBA);

    // The source clip: we accept RGBA.
    gEffectHost->clipDefine(effect, kOfxImageEffectSimpleSourceClipName, &clipProps);
    gPropHost->propSetString(clipProps, kOfxImageEffectPropSupportedComponents, 0, kOfxImageComponentRGBA);

    OfxParamSetHandle ps = nullptr;
    gEffectHost->getParamSet(effect, &ps);

    barry::ParamDefs d(gParamHost, gPropHost, ps);

    // ---- Stroke ---------------------------------------------------------
    // Always active as soon as the effect is applied.
    d.group  ("strokeGroup", "Stroke settings", 1, false);
    d.real   ("strokeWidth",   "Stroke width (%)", 1.0, 0.0, 100.0, 0.0, 5.0, "strokeGroup", false);
    d.choice ("strokeAlign",   "Stroke position", { "Inside", "Center", "Outside" }, 1, "strokeGroup", false);
    d.real   ("strokeOpacity", "Stroke opacity (%)", 100.0, 0.0, 100.0, 0.0, 100.0, "strokeGroup", false);
    d.real   ("feather",       "Feather (%)", 0.0, 0.0, 100.0, 0.0, 20.0, "strokeGroup", false);
    // Roundness is an opening radius. At 100% it used to be a quarter of the
    // frame height, which erased any feature thinner than half the frame and
    // made the top of the slider destructive. 25% of the height is the ceiling
    // now, so the worst case removes features thinner than 12.5% of the height
    // - still strong, but no longer able to swallow a whole subject. The
    // slider's own range stops at the equivalent of 55%, where the corners are
    // already circular on anything smaller than the frame, and the remaining
    // headroom exists only so old projects that stored larger values keep
    // loading rather than snapping.
    d.real   ("roundness",     "Roundness (%)", 0.0, 0.0, 100.0, 0.0, 55.0, "strokeGroup", false);
    // Rounding the stroke is not rounding the picture. Off by default so the
    // effect still only draws on top of the input; on, the picture itself is
    // cut to the same rounded outline.
    d.boolBox("roundImage",    "Round the image too", 0, "strokeGroup", true);
    d.choice ("blendMode",     "Blend mode", { "Normal", "Add", "Screen", "Multiply", "Overlay" }, 0, "strokeGroup", false);

    // ---- Style (Solid / Dashed) -----------------------------------------
    d.group  ("styleGroup", "Style", 1, false);
    d.choice ("strokeStyle", "Stroke style", { "Solid", "Dashed" }, 0, "styleGroup", false);
    d.integer("dashCount",   "Dash count", 24, 1, 200, 1, 80, "styleGroup", true);
    d.real   ("dashRatio",   "Dash length (%)", 50.0, 0.0, 100.0, 0.0, 100.0, "styleGroup", true);
    d.real   ("dashAngle",   "Dash angle (deg)", 0.0, -360.0, 360.0, 0.0, 360.0, "styleGroup", true);
    d.choice ("dashCap",     "Dash cap", { "Flat", "Round" }, 0, "styleGroup", true);

    // ---- Color (Solid / Gradient) ---------------------------------------
    d.group  ("colorGroup", "Color", 1, false);
    d.choice ("colorMode",   "Color mode", { "Solid", "Gradient" }, 0, "colorGroup", false);
    d.rgb    ("strokeColor", "Color 1", 1.0, 1.0, 1.0, "colorGroup", false);
    d.rgb    ("strokeColor2","Color 2", 0.0, 0.6, 1.0, "colorGroup", true);
    d.real   ("gradAngle",   "Gradient angle (deg)", 0.0, -360.0, 360.0, 0.0, 360.0, "colorGroup", true);

    // ---- Glow -----------------------------------------------------------
    d.group  ("glowGroup", "Glow", 1, false);
    d.boolBox("glowOn",        "Glow", 0, "glowGroup", false);
    d.real   ("glowSize",      "Glow size (%)", 2.0, 0.0, 50.0, 0.0, 10.0, "glowGroup", true);
    d.real   ("glowIntensity", "Glow intensity (%)", 60.0, 0.0, 100.0, 0.0, 100.0, "glowGroup", true);

    return kOfxStatOK;
}
