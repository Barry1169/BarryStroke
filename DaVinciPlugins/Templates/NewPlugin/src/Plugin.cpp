// Plugin.cpp
// NewPlugin: an OpenFX image effect for DaVinci Resolve. This file only describes
// the plugin and sends each action to the right place.
//   Host.*        host pointers and the logger
//   Inspector.*   the clips and parameters
//   FrameParams.* every plain parameter, read once per frame
//   Render.*      the pixel loop
//   PixelMath.h   pure per-pixel maths, no OpenFX types
#include <cstdio>
#include <cstring>
#include "Host.h"
#include "Inspector.h"
#include "Render.h"

// Called by the host first. It may only store the pointer; no OFX call here.
static void setHostFunc(OfxHost *hostStruct)
{
    gHost = hostStruct;
}

// Load: fetch the suites we need from the host.
static OfxStatus onLoad(void)
{
    if (!loadSuites())
        return kOfxStatErrMissingHostFeature;
    return kOfxStatOK;
}

// A host may scan with Describe before Load, so fetch the suites on demand.
static bool ensureSuites(void)
{
    if (gEffectHost && gPropHost && gParamHost)
        return true;
    if (!gHost)
        return false;
    (void) onLoad();
    return gEffectHost && gPropHost && gParamHost;
}

// Describe: what the plugin is. Runs once.
static OfxStatus describe(OfxImageEffectHandle effect)
{
    if (!ensureSuites())
        return kOfxStatErrMissingHostFeature;

    OfxPropertySetHandle effectProps = nullptr;
    gEffectHost->getPropertySet(effect, &effectProps);

    // Name and category the host shows to the user.
    gPropHost->propSetString(effectProps, kOfxPropLabel, 0, "NewPlugin");
    gPropHost->propSetString(effectProps, kOfxImageEffectPluginPropGrouping, 0, "BarryOFXPlugin");

    // A filter: one source clip in, one output clip out.
    gPropHost->propSetString(effectProps, kOfxImageEffectPropSupportedContexts, 0, kOfxImageEffectContextFilter);

    // Three depths. The host picks one; input and output share it.
    gPropHost->propSetString(effectProps, kOfxImageEffectPropSupportedPixelDepths, 0, kOfxBitDepthFloat);
    gPropHost->propSetString(effectProps, kOfxImageEffectPropSupportedPixelDepths, 1, kOfxBitDepthShort);
    gPropHost->propSetString(effectProps, kOfxImageEffectPropSupportedPixelDepths, 2, kOfxBitDepthByte);

    gPropHost->propSetInt(effectProps, kOfxImageEffectPropSupportsMultipleClipDepths, 0, 0);

    // The render honours RenderScale and any RenderWindow subset, so say so.
    gPropHost->propSetInt(effectProps, kOfxImageEffectPropSupportsMultiResolution, 0, 1);
    gPropHost->propSetInt(effectProps, kOfxImageEffectPropSupportsTiles, 0, 1);

    return kOfxStatOK;
}

// The single entry point: the host sends every action through here.
static OfxStatus pluginMain(const char *action, const void *handle,
                            OfxPropertySetHandle inArgs, OfxPropertySetHandle /*outArgs*/)
{
    try {
        OfxImageEffectHandle effect = (OfxImageEffectHandle) handle;

        if (strcmp(action, kOfxActionLoad) == 0)
            return onLoad();
        if (strcmp(action, kOfxActionUnload) == 0)
            return kOfxStatOK;
        if (strcmp(action, kOfxActionDescribe) == 0)
            return describe(effect);
        // Create / Destroy must answer kOfxStatOK. ReplyDefault makes some hosts
        // report "No parameter is supported".
        if (strcmp(action, kOfxActionCreateInstance) == 0 ||
            strcmp(action, kOfxActionDestroyInstance) == 0)
            return kOfxStatOK;

        // Everything below dereferences the suites; make sure they were fetched.
        if ((strcmp(action, kOfxImageEffectActionDescribeInContext) == 0 ||
             strcmp(action, kOfxImageEffectActionRender) == 0) && !ensureSuites())
            return kOfxStatErrMissingHostFeature;

        if (strcmp(action, kOfxImageEffectActionDescribeInContext) == 0)
            return describeInContext(effect, inArgs);
        if (strcmp(action, kOfxImageEffectActionRender) == 0)
            return render(effect, inArgs);
    }
    catch (...) {
        // Never let an exception cross into the host.
        return kOfxStatErrUnknown;
    }

    // Every action we don't handle: let the host use its default.
    return kOfxStatReplyDefault;
}

// The plugin's identity card, handed to the host by OfxGetPlugin.
// Do NOT change the identifier after release: saved projects find the plugin by it.
static OfxPlugin gPlugin =
{
    kOfxImageEffectPluginApi,           // pluginApi
    kOfxImageEffectPluginApiVersion,    // apiVersion
    "com.BarryOFXPlugin.NewPlugin",     // pluginIdentifier: unique, no spaces
    1,                                  // pluginVersionMajor
    0,                                  // pluginVersionMinor
    setHostFunc,                        // setHost
    pluginMain                          // mainEntry
};

// The two mandatory exports the host looks up by name.
OfxExport OfxPlugin *OfxGetPlugin(int nth)
{
    if (nth == 0)
        return &gPlugin;
    return nullptr;
}

OfxExport int OfxGetNumberOfPlugins(void)
{
    return 1;
}
