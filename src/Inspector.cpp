// Inspector.cpp
#include "Inspector.h"
#include <cstdio>
#include <initializer_list>

std::string gVisSig;

// ---------------------------------------------------------------------------
// Small helpers: one line per parameter instead of ten.
// The ORDER of the calls is the order in the Inspector. A group must be defined before its children.
// "secret" = hidden at the start. Anything the visibility table can hide must start hidden
// when its default state says so, otherwise Reset leaves it showing.
// ---------------------------------------------------------------------------
namespace {

OfxPropertySetHandle defineBase(OfxParamSetHandle ps, const char *type, const char *name,
                                const char *label, const char *parent, bool secret)
{
    OfxPropertySetHandle p = nullptr;
    gParamHost->paramDefine(ps, type, name, &p);
    gPropHost->propSetString(p, kOfxPropLabel, 0, label);
    if (parent) gPropHost->propSetString(p, kOfxParamPropParent, 0, parent);
    if (secret) gPropHost->propSetInt(p, kOfxParamPropSecret, 0, 1);
    return p;
}

void defineDouble(OfxParamSetHandle ps, const char *name, const char *label, double def,
                  double mn, double mx, double dmn, double dmx, const char *parent = nullptr,
                  bool secret = false)
{
    OfxPropertySetHandle p = defineBase(ps, kOfxParamTypeDouble, name, label, parent, secret);
    gPropHost->propSetDouble(p, kOfxParamPropDefault, 0, def);
    gPropHost->propSetDouble(p, kOfxParamPropMin, 0, mn);
    gPropHost->propSetDouble(p, kOfxParamPropMax, 0, mx);
    gPropHost->propSetDouble(p, kOfxParamPropDisplayMin, 0, dmn);
    gPropHost->propSetDouble(p, kOfxParamPropDisplayMax, 0, dmx);
}

void defineBool(OfxParamSetHandle ps, const char *name, const char *label, int def,
                const char *parent = nullptr, bool secret = false)
{
    OfxPropertySetHandle p = defineBase(ps, kOfxParamTypeBoolean, name, label, parent, secret);
    gPropHost->propSetInt(p, kOfxParamPropDefault, 0, def);
}

void defineChoice(OfxParamSetHandle ps, const char *name, const char *label,
                  std::initializer_list<const char *> options, int def, bool secret = false,
                  const char *parent = nullptr)
{
    OfxPropertySetHandle p = defineBase(ps, kOfxParamTypeChoice, name, label, parent, secret);
    int i = 0;
    for (const char *o : options)
        gPropHost->propSetString(p, kOfxParamPropChoiceOption, i++, o);
    gPropHost->propSetInt(p, kOfxParamPropDefault, 0, def);
}

void defineRGB(OfxParamSetHandle ps, const char *name, const char *label, double r, double g, double b,
               const char *parent = nullptr, bool secret = false)
{
    OfxPropertySetHandle p = defineBase(ps, kOfxParamTypeRGB, name, label, parent, secret);
    gPropHost->propSetDouble(p, kOfxParamPropDefault, 0, r);
    gPropHost->propSetDouble(p, kOfxParamPropDefault, 1, g);
    gPropHost->propSetDouble(p, kOfxParamPropDefault, 2, b);
}

void defineGroup(OfxParamSetHandle ps, const char *name, const char *label, int open, bool secret = false)
{
    OfxPropertySetHandle p = defineBase(ps, kOfxParamTypeGroup, name, label, nullptr, secret);
    gPropHost->propSetInt(p, kOfxParamPropGroupOpen, 0, open);
}

// Show or hide one parameter while the plugin runs (the Secret property).
void setParamHidden(OfxParamSetHandle paramSet, const char *name, bool hidden)
{
    OfxParamHandle h = nullptr;
    if (gParamHost->paramGetHandle(paramSet, name, &h, nullptr) != kOfxStatOK || !h)
        return;
    OfxPropertySetHandle props = nullptr;
    if (gParamHost->paramGetPropertySet(h, &props) != kOfxStatOK || !props)
        return;
    gPropHost->propSetInt(props, kOfxParamPropSecret, 0, hidden ? 1 : 0);
}

int readInt(OfxParamSetHandle ps, const char *name, int def)
{
    OfxParamHandle h = nullptr;
    int v = def;
    if (gParamHost->paramGetHandle(ps, name, &h, nullptr) == kOfxStatOK && h)
        gParamHost->paramGetValueAtTime(h, 0.0, &v);
    return v;
}

double readDouble(OfxParamSetHandle ps, const char *name, double def)
{
    OfxParamHandle h = nullptr;
    double v = def;
    if (gParamHost->paramGetHandle(ps, name, &h, nullptr) == kOfxStatOK && h)
        gParamHost->paramGetValueAtTime(h, 0.0, &v);
    return v;
}

} // namespace

// ---------------------------------------------------------------------------
// Visibility rules. ONE table: "this parameter is visible when ...".
// To hide or show a new control, add one row.
// ---------------------------------------------------------------------------
namespace {

void defineInt(OfxParamSetHandle ps, const char *name, const char *label,
               int def, int mn, int mx, int dmn, int dmx,
               const char *parent = nullptr, bool secret = false)
{
    OfxPropertySetHandle p = defineBase(ps, kOfxParamTypeInteger, name, label, parent, secret);
    gPropHost->propSetInt(p, kOfxParamPropDefault, 0, def);
    gPropHost->propSetInt(p, kOfxParamPropMin, 0, mn);
    gPropHost->propSetInt(p, kOfxParamPropMax, 0, mx);
    gPropHost->propSetInt(p, kOfxParamPropDisplayMin, 0, dmn);
    gPropHost->propSetInt(p, kOfxParamPropDisplayMax, 0, dmx);
}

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
    UiState s;
    s.isDashed   = readInt(ps, "strokeStyle", 0) != 0;
    s.isGradient = readInt(ps, "colorMode",   0) == 1;
    s.glowOn     = readInt(ps, "glowOn",      0) != 0;
    s.rounding   = readDouble(ps, "roundness", 0.0) > 0.0;
    return s;
}

} // namespace

void applyVisibility(OfxParamSetHandle paramSet)
{
    const UiState s = readUiState(paramSet);
    for (const Rule &r : kRules)
        setParamHidden(paramSet, r.param, !r.visible(s));
}

void setGroupOpen(OfxParamSetHandle paramSet, const char *name, bool open)
{
    OfxParamHandle h = nullptr;
    if (gParamHost->paramGetHandle(paramSet, name, &h, nullptr) != kOfxStatOK || !h)
        return;
    OfxPropertySetHandle props = nullptr;
    if (gParamHost->paramGetPropertySet(h, &props) != kOfxStatOK || !props)
        return;
    gPropHost->propSetInt(props, kOfxParamPropGroupOpen, 0, open ? 1 : 0);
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
// ---------------------------------------------------------------------------
OfxStatus describeInContext(OfxImageEffectHandle effect, OfxPropertySetHandle /*inArgs*/)
{
    OfxPropertySetHandle clipProps;

    // The output clip: we produce RGBA.
    gEffectHost->clipDefine(effect, kOfxImageEffectOutputClipName, &clipProps);
    gPropHost->propSetString(clipProps, kOfxImageEffectPropSupportedComponents, 0, kOfxImageComponentRGBA);

    // The source clip: we accept RGBA.
    gEffectHost->clipDefine(effect, kOfxImageEffectSimpleSourceClipName, &clipProps);
    gPropHost->propSetString(clipProps, kOfxImageEffectPropSupportedComponents, 0, kOfxImageComponentRGBA);

    OfxParamSetHandle ps = nullptr;
    gEffectHost->getParamSet(effect, &ps);

    // ---- Stroke ---------------------------------------------------------
    // Always active as soon as the effect is applied.
    defineGroup (ps, "strokeGroup", "Stroke settings", 1, false);
    defineDouble(ps, "strokeWidth",   "Stroke width (%)", 1.0, 0.0, 100.0, 0.0, 5.0, "strokeGroup", false);
    defineChoice(ps, "strokeAlign",   "Stroke position", { "Inside", "Center", "Outside" }, 1, false, "strokeGroup");
    defineDouble(ps, "strokeOpacity", "Stroke opacity (%)", 100.0, 0.0, 100.0, 0.0, 100.0, "strokeGroup", false);
    defineDouble(ps, "feather",       "Feather (%)", 0.0, 0.0, 100.0, 0.0, 20.0, "strokeGroup", false);
    // Roundness is an opening radius. At 100% it used to be a quarter of the
    // frame height, which erased any feature thinner than half the frame and
    // made the top of the slider destructive. 25% of the height is the ceiling
    // now, so the worst case removes features thinner than 12.5% of the height
    // - still strong, but no longer able to swallow a whole subject. The
    // slider's own range stops at the equivalent of 55%, where the corners are
    // already circular on anything smaller than the frame, and the remaining
    // headroom exists only so old projects that stored larger values keep
    // loading rather than snapping.
    defineDouble(ps, "roundness",     "Roundness (%)", 0.0, 0.0, 100.0, 0.0, 55.0, "strokeGroup", false);
    // Rounding the stroke is not rounding the picture. Off by default so the
    // effect still only draws on top of the input; on, the picture itself is
    // cut to the same rounded outline.
    defineBool  (ps, "roundImage",    "Round the image too", 0, "strokeGroup", true);
    defineChoice(ps, "blendMode",     "Blend mode", { "Normal", "Add", "Screen", "Multiply", "Overlay" }, 0, false, "strokeGroup");

    // ---- Style (Solid / Dashed) -----------------------------------------
    defineGroup (ps, "styleGroup", "Style", 1, false);
    defineChoice(ps, "strokeStyle", "Stroke style", { "Solid", "Dashed" }, 0, false, "styleGroup");
    defineInt   (ps, "dashCount",   "Dash count", 24, 1, 200, 1, 80, "styleGroup", true);
    defineDouble(ps, "dashRatio",   "Dash length (%)", 50.0, 0.0, 100.0, 0.0, 100.0, "styleGroup", true);
    defineDouble(ps, "dashAngle",   "Dash angle (deg)", 0.0, -360.0, 360.0, 0.0, 360.0, "styleGroup", true);
    defineChoice(ps, "dashCap",     "Dash cap", { "Flat", "Round" }, 0, true, "styleGroup");

    // ---- Color (Solid / Gradient) ---------------------------------------
    defineGroup (ps, "colorGroup", "Color", 1, false);
    defineChoice(ps, "colorMode",   "Color mode", { "Solid", "Gradient" }, 0, false, "colorGroup");
    defineRGB   (ps, "strokeColor", "Color 1", 1.0, 1.0, 1.0, "colorGroup", false);
    defineRGB   (ps, "strokeColor2","Color 2", 0.0, 0.6, 1.0, "colorGroup", true);
    defineDouble(ps, "gradAngle",   "Gradient angle (deg)", 0.0, -360.0, 360.0, 0.0, 360.0, "colorGroup", true);

    // ---- Glow -----------------------------------------------------------
    defineGroup (ps, "glowGroup", "Glow", 1, false);
    defineBool  (ps, "glowOn",        "Glow", 0, "glowGroup", false);
    defineDouble(ps, "glowSize",      "Glow size (%)", 2.0, 0.0, 50.0, 0.0, 10.0, "glowGroup", true);
    defineDouble(ps, "glowIntensity", "Glow intensity (%)", 60.0, 0.0, 100.0, 0.0, 100.0, "glowGroup", true);

    return kOfxStatOK;
}
