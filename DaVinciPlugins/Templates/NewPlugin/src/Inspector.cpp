// Inspector.cpp
#include "Inspector.h"
#include "barry/ParamDefs.h"

// ---------------------------------------------------------------------------
// DescribeInContext. Inspector order, top to bottom.
//
// Each parameter is one barry::ParamDefs call. The call order IS the Inspector
// order, and each script name is saved-project data: never rename one. Add new
// controls at the end of their section.
// ---------------------------------------------------------------------------
OfxStatus describeInContext(OfxImageEffectHandle effect, OfxPropertySetHandle /*inArgs*/)
{
    if (!gEffectHost || !gPropHost || !gParamHost)
        return kOfxStatErrMissingHostFeature;

    OfxPropertySetHandle clipProps = nullptr;

    // The output clip: we produce RGBA.
    gEffectHost->clipDefine(effect, kOfxImageEffectOutputClipName, &clipProps);
    gPropHost->propSetString(clipProps, kOfxImageEffectPropSupportedComponents, 0, kOfxImageComponentRGBA);

    // The source clip: we accept RGBA.
    gEffectHost->clipDefine(effect, kOfxImageEffectSimpleSourceClipName, &clipProps);
    gPropHost->propSetString(clipProps, kOfxImageEffectPropSupportedComponents, 0, kOfxImageComponentRGBA);

    OfxParamSetHandle ps = nullptr;
    gEffectHost->getParamSet(effect, &ps);

    barry::ParamDefs defs(gParamHost, gPropHost, ps);

    // ---- Settings -------------------------------------------------------
    defs.group("settingsGroup", "Settings", 1);
    defs.real ("opacity", "Opacity (%)", 100.0, 0.0, 100.0, 0.0, 100.0, "settingsGroup");

    return kOfxStatOK;
}
