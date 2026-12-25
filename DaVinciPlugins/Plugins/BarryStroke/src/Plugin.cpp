// Plugin.cpp
// BarryStroke: a standalone stroke effect for DaVinci Resolve (OpenFX image effect).
// It draws a stroke around the input's visible (alpha) boundaries automatically.
// This file only describes the plugin and sends each action to the right place.
//   Host.*        host pointers and the logger
//   Inspector.*   parameters, and showing / hiding them
//   FrameParams.* every plain parameter, read once per frame
//   Render.*      the pixel loop
//   Stroke.h AlphaDist.h   pure maths, no OpenFX types
#include <cstdio>
#include <cstring>
// The version is defined by CMakeLists.txt (project(VERSION ...)) and passed in
// by the build. The fallback keeps a hand compile - g++ src/*.cpp, no CMake -
// working; it must match CMakeLists.txt.
#ifndef BARRYSTROKE_VERSION_MAJOR
#define BARRYSTROKE_VERSION_MAJOR 2
#endif
#ifndef BARRYSTROKE_VERSION_MINOR
#define BARRYSTROKE_VERSION_MINOR 1
#endif
#include "Host.h"
#include "Inspector.h"
#include "Render.h"
#include "Regions.h"

// Called by the host first, before anything else. It may only store the
// pointer; the header forbids calling any OFX function here.
static void setHostFunc(OfxHost *hostStruct)
{
    gHost = hostStruct;
}

// Load: fetch the suites we need from the host.
static OfxStatus onLoad(void)
{
    if (!gHost)
        return kOfxStatErrMissingHostFeature;

    gEffectHost = (OfxImageEffectSuiteV1 *) gHost->fetchSuite(gHost->host, kOfxImageEffectSuite, 1);
    gPropHost   = (OfxPropertySuiteV1 *)    gHost->fetchSuite(gHost->host, kOfxPropertySuite, 1);
    gParamHost  = (OfxParameterSuiteV1 *)   gHost->fetchSuite(gHost->host, kOfxParameterSuite, 1);

    // The draw suite is optional, so it is not part of the checks below.
    gDrawHost = (OfxDrawSuiteV1 *) gHost->fetchSuite(gHost->host, kOfxDrawSuite, 1);
    logLine(gDrawHost ? "draw suite: available" : "draw suite: NOT available");

    if (!gEffectHost || !gPropHost || !gParamHost)
        return kOfxStatErrMissingHostFeature;

    return kOfxStatOK;
}

// Describe stage 1: what the plugin is. Runs once.
static OfxStatus describe(OfxImageEffectHandle effect)
{
    OfxPropertySetHandle effectProps;
    gEffectHost->getPropertySet(effect, &effectProps);

    // Name and category the host shows to the user.
    gPropHost->propSetString(effectProps, kOfxPropLabel, 0, "BarryStroke");
    gPropHost->propSetString(effectProps, kOfxImageEffectPluginPropGrouping, 0, "BarryOFXPlugin");

    // A filter: one source clip in, one output clip out.
    gPropHost->propSetString(effectProps, kOfxImageEffectPropSupportedContexts, 0, kOfxImageEffectContextFilter);

    // Declare three depths. The host picks one; input and output share it.
    gPropHost->propSetString(effectProps, kOfxImageEffectPropSupportedPixelDepths, 0, kOfxBitDepthFloat);
    gPropHost->propSetString(effectProps, kOfxImageEffectPropSupportedPixelDepths, 1, kOfxBitDepthShort);
    gPropHost->propSetString(effectProps, kOfxImageEffectPropSupportedPixelDepths, 2, kOfxBitDepthByte);

    gPropHost->propSetInt(effectProps, kOfxImageEffectPropSupportsMultipleClipDepths, 0, 0);

    // How many simultaneous renders this plugin can cope with.
    //
    // Render() touches no state shared between instances: the only mutable
    // data is either a local or a thread_local scratch buffer (see the
    // thread_local scalars in Render.cpp and AlphaDist.h). So instances are
    // safe to render at the same time, which is what InstanceSafe means.
    //
    // It is deliberately NOT FullySafe: a single instance is never asked to
    // render two windows at once, and AlphaDist already spreads one render
    // over several threads itself (detail::parallelFor). Declaring FullySafe
    // would let a host add a second layer of parallelism on top, which
    // oversubscribes the CPU for no gain. It would also require renaming the
    // existing thread_local buffers, because two renders of the same instance
    // can land on the same thread.
    gPropHost->propSetString(effectProps, kOfxImageEffectPluginRenderThreadSafety, 0,
                             kOfxImageEffectRenderInstanceSafe);

    // Render() honours RenderScale and image offsets. Keep tiles disabled:
    // the alpha-distance field and the opaque frame reference need the complete
    // source RoD, not a partial render-window image.
    gPropHost->propSetInt(effectProps, kOfxImageEffectPropSupportsTiles, 0, 0);
    gPropHost->propSetInt(effectProps, kOfxImageEffectPropSupportsMultiResolution, 0, 1);

    // Render() composites premultiplied RGBA (see compositeStroke in Stroke.h).
    gPropHost->propSetString(effectProps, kOfxImageEffectPropPreMultiplication, 0,
                             kOfxImagePreMultiplied);

    return kOfxStatOK;
}

static bool hostSupportsMultiResolution()
{
    int supported = 0;
    return gHost && gPropHost && gHost->host &&
           gPropHost->propGetInt(gHost->host, kOfxImageEffectPropSupportsMultiResolution,
                                 0, &supported) == kOfxStatOK && supported != 0;
}

// The output canvas must include any part of the stroke that lies outside the
// source RoD. In particular, an Outside stroke cannot be drawn if the host
// continues to clip the output to the source rectangle.
static OfxStatus getRegionOfDefinition(OfxImageEffectHandle effect,
                                       OfxPropertySetHandle inArgs,
                                       OfxPropertySetHandle outArgs)
{
    if (!inArgs || !outArgs)
        return kOfxStatFailed;

    char dbg[1024];
    const int multi = hostSupportsMultiResolution();
    // Resolve calls this action even when its host descriptor reports
    // multiRes=0. Try the expanded RoD anyway and let the render diagnostics
    // show whether the host honors it; do not silently discard Outside reach.
    std::snprintf(dbg, sizeof(dbg),
                  "ROD action multiRes=%d; calculating expanded RoD", multi);
    logLine(dbg);

    double time = 0.0;
    double renderScale[2] = { 1.0, 1.0 };
    gPropHost->propGetDouble(inArgs, kOfxPropTime, 0, &time);
    barrystroke::getRenderScale(inArgs, renderScale);

    OfxRectD sourceRod = { 0.0, 0.0, 0.0, 0.0 };
    if (!barrystroke::getSourceRod(effect, time, sourceRod)) {
        logLine("ROD action default: source RoD is unavailable or infinite");
        return kOfxStatReplyDefault;
    }

    OfxParamSetHandle params = nullptr;
    gEffectHost->getParamSet(effect, &params);
    const FrameParams fp = readFrameParams(params, time);
    if (!multi && fp.strokePos != kStrokeOutside) {
        std::snprintf(dbg, sizeof(dbg),
                      "ROD action default: host multi-resolution is unavailable for pos=%d",
                      fp.strokePos);
        logLine(dbg);
        return kOfxStatReplyDefault;
    }
    double extent[2] = { 0.0, 0.0 };
    barrystroke::getFrameExtent(effect, &sourceRod, extent);
    const barrystroke::StrokeMetrics metrics =
        barrystroke::strokeMetrics(fp, extent, renderScale);
    const double reach = barrystroke::outwardReach(metrics, fp.strokePos);
    if (reach <= 0.0) {
        std::snprintf(dbg, sizeof(dbg),
                      "ROD action default: no outward reach pos=%d width=%.6g",
                      fp.strokePos, metrics.width);
        logLine(dbg);
        return kOfxStatReplyDefault;
    }
    OfxRectD rod = barrystroke::outputRod(sourceRod, fp, extent, renderScale);
    // Do not shrink a host-provided project/Transform canvas. The host
    // initialises this property to its default RoD before this action.
    double hostValues[4] = { 0.0, 0.0, 0.0, 0.0 };
    const OfxStatus hostStatus =
        gPropHost->propGetDoubleN(outArgs, kOfxImageEffectPropRegionOfDefinition,
                                  4, hostValues);
    if (hostStatus == kOfxStatOK) {
        const OfxRectD hostRod = { hostValues[0], hostValues[1],
                                   hostValues[2], hostValues[3] };
        if (barrystroke::finiteRod(hostRod))
            rod = barrystroke::unionRod(rod, hostRod);
    }
    std::snprintf(dbg, sizeof(dbg),
                  "ROD pos=%d width=%.6g reach=%.6g scale=%.6g,%.6g "
                  "extent=%.6g,%.6g src=%.6g,%.6g,%.6g,%.6g "
                  "host=%.6g,%.6g,%.6g,%.6g hostStatus=%d out=%.6g,%.6g,%.6g,%.6g",
                  fp.strokePos, metrics.width, reach, renderScale[0], renderScale[1],
                  extent[0], extent[1], sourceRod.x1, sourceRod.y1, sourceRod.x2, sourceRod.y2,
                  hostValues[0], hostValues[1], hostValues[2], hostValues[3], (int) hostStatus,
                  rod.x1, rod.y1, rod.x2, rod.y2);
    logLine(dbg);
    if (gPropHost->propSetDoubleN(outArgs, kOfxImageEffectPropRegionOfDefinition,
                                  4, &rod.x1) != kOfxStatOK) {
        logLine("ROD action default: could not set output RoD");
        return kOfxStatReplyDefault;
    }
    return kOfxStatOK;
}

// The distance field needs the complete source RoD, even when the host asks
// for only a small output window. Pixels beyond the source RoD are transparent
// and are synthesised by Render.cpp; they do not need to be fetched upstream.
static OfxStatus getRegionsOfInterest(OfxImageEffectHandle effect,
                                      OfxPropertySetHandle inArgs,
                                      OfxPropertySetHandle outArgs)
{
    if (!inArgs || !outArgs)
        return kOfxStatFailed;

    double time = 0.0;
    gPropHost->propGetDouble(inArgs, kOfxPropTime, 0, &time);
    OfxRectD sourceRod = { 0.0, 0.0, 0.0, 0.0 };
    if (!barrystroke::getSourceRod(effect, time, sourceRod)) {
        logLine("ROI action default: source RoD is unavailable or infinite");
        return kOfxStatReplyDefault;
    }

    double requestedRoi[4] = { 0.0, 0.0, 0.0, 0.0 };
    const OfxStatus roiStatus =
        gPropHost->propGetDoubleN(inArgs, kOfxImageEffectPropRegionOfInterest,
                                  4, requestedRoi);
    char dbg[768];
    std::snprintf(dbg, sizeof(dbg),
                  "ROI source=%.6g,%.6g,%.6g,%.6g requested=%.6g,%.6g,%.6g,%.6g status=%d",
                  sourceRod.x1, sourceRod.y1, sourceRod.x2, sourceRod.y2,
                  requestedRoi[0], requestedRoi[1], requestedRoi[2], requestedRoi[3],
                  (int) roiStatus);
    logLine(dbg);
    const OfxStatus setStatus =
        gPropHost->propSetDoubleN(outArgs, "OfxImageClipPropRoI_Source",
                                  4, &sourceRod.x1);
    if (setStatus != kOfxStatOK) {
        std::snprintf(dbg, sizeof(dbg), "ROI could not set source RoI status=%d", (int) setStatus);
        logLine(dbg);
        return kOfxStatReplyDefault;
    }
    return kOfxStatOK;
}

// A parameter changed: the Stroke checkbox.
static OfxStatus onInstanceChanged(OfxImageEffectHandle effect, OfxPropertySetHandle inArgs)
{
    char *changed = nullptr;
    gPropHost->propGetString(inArgs, kOfxPropName, 0, &changed);
    logLine(changed ? changed : "(instance changed: no name)");
    if (!changed)
        return kOfxStatReplyDefault;

    OfxParamSetHandle ps = nullptr;
    gEffectHost->getParamSet(effect, &ps);

    if (strcmp(changed, "strokeStyle") == 0 || strcmp(changed, "colorMode") == 0 ||
        strcmp(changed, "glowOn") == 0      || strcmp(changed, "roundness") == 0) {
        gVisSig.clear();
        applyVisibility(ps);
        return kOfxStatOK;
    }

    return kOfxStatReplyDefault;
}

// The single entry point: the host sends every action through here.
static OfxStatus pluginMain(const char *action, const void *handle,
                            OfxPropertySetHandle inArgs, OfxPropertySetHandle outArgs)
{
    try {
        OfxImageEffectHandle effect = (OfxImageEffectHandle) handle;
        if (strcmp(action, kOfxActionLoad) == 0 ||
            strcmp(action, kOfxActionDescribe) == 0 ||
            strcmp(action, kOfxImageEffectActionDescribeInContext) == 0 ||
            strcmp(action, kOfxActionCreateInstance) == 0 ||
            strcmp(action, kOfxActionDestroyInstance) == 0)
            logLine(action);

        if (strcmp(action, kOfxActionLoad) == 0)
            return onLoad();
        if (strcmp(action, kOfxActionDescribe) == 0)
            return describe(effect);
        if (strcmp(action, kOfxImageEffectActionDescribeInContext) == 0)
            return describeInContext(effect, inArgs);
        if (strcmp(action, kOfxImageEffectActionGetRegionOfDefinition) == 0)
            return getRegionOfDefinition(effect, inArgs, outArgs);
        if (strcmp(action, kOfxImageEffectActionGetRegionsOfInterest) == 0)
            return getRegionsOfInterest(effect, inArgs, outArgs);
        if (strcmp(action, kOfxActionCreateInstance) == 0) {
            gVisSig.clear();   // a new instance: the Inspector must be arranged again
            return kOfxStatOK;
        }
        if (strcmp(action, kOfxActionDestroyInstance) == 0)
            return kOfxStatOK;
        if (strcmp(action, kOfxImageEffectActionRender) == 0)
            return render(effect, inArgs);
        if (strcmp(action, kOfxActionInstanceChanged) == 0)
            return onInstanceChanged(effect, inArgs);
    }
    catch (...) {
        // Never let an exception cross into the host.
        return kOfxStatErrUnknown;
    }

    // Every action we don't handle: let the host use its default.
    return kOfxStatReplyDefault;
}

// The plugin's identity card, handed to the host by OfxGetPlugin.
// Do NOT change the identifier: saved projects find the plugin by it.
static OfxPlugin gPlugin =
{
    kOfxImageEffectPluginApi,           // pluginApi
    kOfxImageEffectPluginApiVersion,    // apiVersion
    "com.BarryOFXPlugin.BarryStroke",   // pluginIdentifier: unique, no spaces
    BARRYSTROKE_VERSION_MAJOR,          // pluginVersionMajor (from CMakeLists.txt)
    BARRYSTROKE_VERSION_MINOR,          // pluginVersionMinor
    setHostFunc,                        // setHost
    pluginMain                          // mainEntry
};

// The two mandatory exports the host looks up by name.
OfxExport OfxPlugin *OfxGetPlugin(int nth)
{
    logLine("OfxGetPlugin called");
    if (nth == 0)
        return &gPlugin;
    return nullptr;
}

OfxExport int OfxGetNumberOfPlugins(void)
{
    logLine("OfxGetNumberOfPlugins called");
    return 1;
}
