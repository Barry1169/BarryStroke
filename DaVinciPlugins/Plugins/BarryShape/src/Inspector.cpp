// Inspector.cpp
#include "Inspector.h"
#include "Fill.h"
#include "barry/ParamDefs.h"
#include "barry/ParamValues.h"
#include <cstdio>
#include <string>

std::string gVisSig;

// ---------------------------------------------------------------------------
// The define helpers and the typed parameter reads are shared (Shared/include/barry/).
// What stays here: the colour range below, the visibility table, and the signature
// that stops the Inspector being rearranged on every event.
// ---------------------------------------------------------------------------
namespace {

// A colour with a 0..1 range. barry::ParamDefs::rgb() sets the defaults only
// (BarryStroke's rule), so BarryShape adds its range here: its colour picker
// accepts the same values as before.
void defineColor(barry::ParamDefs &defs, const char *name, const char *label,
                 double r, double g, double b, const char *parent = nullptr, bool secret = false)
{
    barry::Props p = defs.rgb(name, label, r, g, b, parent, secret);
    for (int i = 0; i < 3; ++i) {
        p.setDouble(kOfxParamPropMin, i, 0.0);
        p.setDouble(kOfxParamPropMax, i, 1.0);
        p.setDouble(kOfxParamPropDisplayMin, i, 0.0);
        p.setDouble(kOfxParamPropDisplayMax, i, 1.0);
    }
}

} // namespace

// ---------------------------------------------------------------------------
// Visibility rules. ONE table: "this parameter is visible when ...".
// To hide or show a new control, add one row.
// ---------------------------------------------------------------------------
namespace {

struct UiState {
    bool fillOn;
    int  fillType;      // 0 None, 1 Solid, 2 Linear, 3 Radial, 4 Angular, 5 Diamond
    bool strokeOn;
    bool perCorner;
    bool hasPoints;
    bool used[kMaxPts]; // slot is in the outline
};

struct Rule {
    const char *param;
    bool (*visible)(const UiState &);
};

const Rule kRules[] = {
    // Fill
    { "fillGroup",    [](const UiState &s) { return s.fillOn; } },
    { "fillType",     [](const UiState &s) { return s.fillOn; } },
    { "shapeOpacity", [](const UiState &s) { return s.fillOn && s.fillType != kFillNone; } },
    { "fillColor",    [](const UiState &s) { return s.fillOn && s.fillType != kFillNone; } },
    { "fillColor2",   [](const UiState &s) { return s.fillOn && s.fillType >= kFillLinear; } },
    // Radial has no direction, so no angle. Linear, angular and diamond use it.
    { "gradAngle",    [](const UiState &s) { return s.fillOn && s.fillType >= kFillLinear && s.fillType != kFillRadial; } },
    // Stroke
    { "strokeGroup",  [](const UiState &s) { return s.strokeOn; } },
    { "strokeWidth",  [](const UiState &s) { return s.strokeOn; } },
    { "strokeAlign",  [](const UiState &s) { return s.strokeOn; } },
    { "strokeColor",  [](const UiState &s) { return s.strokeOn; } },
    { "strokeOpacity", [](const UiState &s) { return s.strokeOn; } },
    // Corner radii folder
    { "radiiGroup",   [](const UiState &s) { return s.perCorner && s.hasPoints; } },
};

UiState readUiState(OfxParamSetHandle ps, const std::vector<int> &slots)
{
    // Time 0.0, as before: the Inspector follows the current values, not a keyframe.
    const barry::ParamValues pv(gParamHost, gPropHost, ps, 0.0);
    UiState s;
    s.fillOn    = pv.boolOr("fillOn", true);
    s.fillType  = pv.intOr("fillType", kFillSolid);
    s.strokeOn  = pv.boolOr("strokeOn", false);
    s.perCorner = pv.boolOr("perCornerRadius", false);
    s.hasPoints = !slots.empty();
    for (int i = 0; i < kMaxPts; ++i) s.used[i] = false;
    for (int sl : slots)
        if (sl >= 0 && sl < kMaxPts) s.used[sl] = true;
    return s;
}

} // namespace

void applyVisibility(OfxParamSetHandle paramSet, const std::vector<int> &slots)
{
    const UiState s = readUiState(paramSet, slots);
    for (const Rule &r : kRules)
        barry::setParamHidden(gParamHost, gPropHost, paramSet, r.param, !r.visible(s));
    // One row per two point slots: shown only if Custom corners is on and one of its two points is in the outline.
    for (int k = 0; k < kMaxPts / 2; ++k) {
        char nm[16];
        snprintf(nm, sizeof(nm), "crp%d", k);
        barry::setParamHidden(gParamHost, gPropHost, paramSet, nm, !(s.perCorner && (s.used[2 * k] || s.used[2 * k + 1])));
    }
}

void setGroupOpen(OfxParamSetHandle paramSet, const char *name, bool open)
{
    barry::setGroupOpen(gParamHost, gPropHost, paramSet, name, open);
}

void syncVisibility(OfxParamSetHandle paramSet, const void *instKey, const std::vector<int> &slots)
{
    const UiState s = readUiState(paramSet, slots);
    std::string sig = std::to_string((unsigned long long)(size_t) instKey) + "|"
                    + (s.fillOn ? "F" : "f") + std::to_string(s.fillType)
                    + (s.strokeOn ? "S" : "s") + (s.perCorner ? "C" : "c") + "|";
    for (int sl : slots)
        sig += std::to_string(sl) + ",";
    if (sig == gVisSig)
        return;
    gVisSig = sig;
    applyVisibility(paramSet, slots);
}

// ---------------------------------------------------------------------------
// DescribeInContext. Inspector order, top to bottom:
//   Shape, Fill, Stroke, Transform, Corner radius, Points, then hidden leftovers.
//
// Every parameter below is one barry::ParamDefs call. The call order IS the
// Inspector order, and each script name is saved-project ABI: never rename one,
// and add new controls at the end of their section.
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

    barry::ParamDefs defs(gParamHost, gPropHost, ps);

    // ---- Shape ----------------------------------------------------------
    // Picking a shape applies it at once. Editing a point by hand sets this back to Custom.
    defs.choice("shapeKind", "Shape", { "Custom", "Triangle", "Rectangle", "Circle", "Star", "Heart", "Arrow" }, 1);   // default: Triangle
    defs.button("clearShape", "Clear shape");

    // ---- Fill -----------------------------------------------------------
    // The Fill folder is hidden until the Fill checkbox is on.
    // Option order never changes: saved projects store the number, not the text. New types go at the end.
    defs.boolBox("fillOn", "Fill", 1);
    defs.group  ("fillGroup", "Fill settings", 1);
    defs.choice ("fillType", "Fill type", { "None", "Solid", "Linear gradient", "Radial gradient", "Angular gradient", "Diamond gradient" }, 1, "fillGroup", false);
    defineColor (defs, "fillColor", "Fill color", 0.0, 1.0, 0.0, "fillGroup");
    defineColor (defs, "fillColor2", "Gradient end color", 0.0, 0.0, 1.0, "fillGroup", true);   // shown for Gradient only
    defs.real   ("gradAngle", "Gradient angle", 0.0, -3600.0, 3600.0, -180.0, 180.0, "fillGroup", true);   // shown for Gradient only
    defs.real   ("shapeOpacity", "Opacity (%)", 100.0, 0.0, 100.0, 0.0, 100.0, "fillGroup");

    // ---- Stroke ---------------------------------------------------------
    // The Stroke folder is hidden until the Stroke checkbox is on.
    defs.boolBox("strokeOn", "Stroke", 0);
    defs.group  ("strokeGroup", "Stroke settings", 1, true);
    defs.real   ("strokeWidth", "Stroke width (%)", 0.0, 0.0, 100.0, 0.0, 5.0, "strokeGroup", true);
    defs.choice ("strokeAlign", "Stroke position", { "Inside", "Center", "Outside" }, 1, "strokeGroup", true);
    defineColor (defs, "strokeColor", "Stroke color", 1.0, 1.0, 1.0, "strokeGroup", true);
    defs.real   ("strokeOpacity", "Stroke opacity (%)", 100.0, 0.0, 100.0, 0.0, 100.0, "strokeGroup", true);

    // ---- Corner radius --------------------------------------------------
    defs.group  ("cornerGroup", "Corner radius", 1);
    defs.real   ("cornerRadius", "Corner radius (%)", 0.0, 0.0, 100.0, 0.0, 20.0, "cornerGroup");
    defs.real   ("cornerSmoothing", "Corner smoothing (%)", 0.0, 0.0, 100.0, 0.0, 100.0, "cornerGroup");
    defs.boolBox("perCornerRadius", "Custom corners", 0, "cornerGroup");
    defs.button ("copyRadius", "Copy radius to all corners", "cornerGroup", true);   // hidden: ticking Custom corners copies the radius now

    // Custom corners: two corners per row, as two number boxes. Hidden until Custom corners is on;
    // a row shows only if one of its two points is in the outline.
    defs.group("radiiGroup", "Custom corner radii", 0, true);
    for (int k = 0; k < kMaxPts / 2; ++k) {
        char nm[16], lb[48];
        snprintf(nm, sizeof(nm), "crp%d", k);
        snprintf(lb, sizeof(lb), "Radius points %d & %d (%%)", 2 * k + 1, 2 * k + 2);
        barry::Props rp = defs.raw(kOfxParamTypeDouble2D, nm, lb, "radiiGroup", true);
        rp.setString(kOfxParamPropDoubleType, 0, kOfxParamDoubleTypePlain);
        for (int i = 0; i < 2; ++i) {
            rp.setDouble(kOfxParamPropDefault, i, 0.0);
            rp.setDouble(kOfxParamPropMin, i, 0.0);
            rp.setDouble(kOfxParamPropMax, i, 100.0);
            rp.setDouble(kOfxParamPropDisplayMin, i, 0.0);
            rp.setDouble(kOfxParamPropDisplayMax, i, 20.0);
        }
    }

    // ---- Transform ------------------------------------------------------
    defs.group("transformGroup", "Transform", 1);
    defs.real ("feather",       "Feather (%)",   0.0,   0.0,  100.0,    0.0,  20.0, "transformGroup");
    defs.real ("offsetX",       "Offset X (%)",  0.0, -1000.0, 1000.0, -100.0, 100.0, "transformGroup");
    defs.real ("offsetY",       "Offset Y (%)",  0.0, -1000.0, 1000.0, -100.0, 100.0, "transformGroup");
    defs.real ("shapeScale",    "Scale (%)",   100.0,    1.0, 1000.0,   10.0, 300.0, "transformGroup");
    defs.real ("shapeRotation", "Rotation (deg)", 0.0, -3600.0, 3600.0, -180.0, 180.0, "transformGroup");

    // ---- Points ---------------------------------------------------------
    defs.group("pointsGroup", "Points (advanced)", 0);
    for (int i = 0; i < kMaxPts; ++i) {
        char nm[16], lb[24];
        snprintf(nm, sizeof(nm), "pt%d", i);
        snprintf(lb, sizeof(lb), "Point %d", i);
        barry::Props sp = defs.raw(kOfxParamTypeDouble2D, nm, lb, "pointsGroup", false);
        sp.setString(kOfxParamPropDoubleType, 0, kOfxParamDoubleTypePlain);
        for (int d = 0; d < 2; ++d) {
            sp.setDouble(kOfxParamPropDefault, d, 0.5);
            // Points are fractions of the frame; allow dragging a little outside it.
            sp.setDouble(kOfxParamPropMin, d, -1.0);
            sp.setDouble(kOfxParamPropMax, d, 2.0);
            sp.setDouble(kOfxParamPropDisplayMin, d, 0.0);
            sp.setDouble(kOfxParamPropDisplayMax, d, 1.0);
        }
    }

    // Auto Key on = shape keyframes blend (morph) between shapes. Off = the shape switches at each keyframe.
    defs.boolBox("autoKey", "Auto Key", 1);

    // Transparent background: on = the shape alone on transparent. Off = the shape is drawn over the clip.
    defs.boolBox("bgTransparent", "Transparent background", 0);

    // ---- Hidden: the overlay manages these ------------------------------
    // Order: which slots make the outline, in order, for example "0,1,2".
    defs.text("order", "Order", "", true);

    // Which preset was applied last (0 = none). Stops a repeated change event from re-applying it.
    {
        barry::Props dp = defs.raw(kOfxParamTypeInteger, "shapeDone", "Shape applied", nullptr, true);
        dp.setInt(kOfxParamPropDefault, 0, 0);
    }

    // Shape keyframes: "time:shape;time:shape;", written when a shape is picked with Auto Key on.
    defs.text("shapeTrack", "Shape keyframes", "", true);

    // The global Corner radius the per-corner sliders were last in step with (see shiftCornerRadii).
    defs.real("cornerBase", "Corner base", 0.0, 0.0, 100.0, 0.0, 100.0, nullptr, true);

    // ---- Hidden leftovers, kept so old projects load --------------------
    defs.choice ("morphTo", "Morph to", { "None", "Triangle", "Rectangle", "Circle", "Star", "Heart", "Arrow" }, 0, nullptr, true);   // removed feature, kept so old projects load
    defs.real   ("morphAmount", "Morph amount (%)", 0.0, 0.0, 100.0, 0.0, 100.0, nullptr, true);
    defs.boolBox("morphFlip", "Flip direction", 0, nullptr, true);
    defs.choice ("background", "Background", { "Source", "Transparent" }, 0, nullptr, true);   // replaced by bgTransparent
    defs.boolBox("invertMask", "Invert", 0, nullptr, true);
    defs.choice ("viewMode", "View", { "Result", "Matte" }, 0, nullptr, true);
    defs.boolBox("fillCut", "Fill cut area", 0, nullptr, true);
    defs.choice ("strokePosition", "Stroke position", { "Center", "Inside", "Outside" }, 0, nullptr, true);   // old order
    // The old preset buttons. The Shape dropdown replaced them.
    defs.button("shapeTriangle",  "Triangle",  nullptr, true);
    defs.button("shapeRectangle", "Rectangle", nullptr, true);
    defs.button("shapeCircle",    "Circle",    nullptr, true);
    defs.button("shapeStar",      "Star",      nullptr, true);

    return kOfxStatOK;
}
