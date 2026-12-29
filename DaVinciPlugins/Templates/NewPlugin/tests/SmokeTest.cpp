// SmokeTest.cpp
// Drives the plugin's real entry point (OfxGetPlugin) through a small fake host.
// It checks the identity, Describe and DescribeInContext, and the render for the
// Byte, Short and Float depths. No DaVinci Resolve is needed.
//
// Returns 0 when every check passes. Add a check next to the one it is like.
#include "ofxCore.h"
#include "ofxImageEffect.h"
#include "ofxParam.h"
#include "ofxProperty.h"
#include "PixelMath.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

OfxExport OfxPlugin *OfxGetPlugin(int nth);

// ---------------------------------------------------------------------------
// Fake host: a property store, parameters, clips and images.
// ---------------------------------------------------------------------------
namespace {

struct Val {
    int k = 0;              // 1 string, 2 int, 3 double, 4 pointer
    std::string s;
    int i = 0;
    double d = 0.0;
    void *p = nullptr;
};

struct FakeProps {
    std::map<std::pair<std::string, int>, Val> v;
};

FakeProps *P(OfxPropertySetHandle h) { return reinterpret_cast<FakeProps *>(h); }
OfxPropertySetHandle H(FakeProps *p) { return reinterpret_cast<OfxPropertySetHandle>(p); }

struct FakeParam {
    std::string name;
    FakeProps props;
};

struct FakeSet {
    std::vector<std::unique_ptr<FakeParam>> params;
};

struct FakeClip {
    FakeProps props;   // clip properties
    FakeProps image;   // the image we hand out: data, bounds, rowBytes, depth
};

struct FakeEffect {
    FakeProps props;
    FakeSet set;
    std::map<std::string, std::unique_ptr<FakeClip>> clips;
};

FakeEffect gEffect;
FakeProps gInArgs;
FakeProps gHostProps;
OfxHost gFakeHost;

FakeParam *findParam(const char *name)
{
    for (auto &p : gEffect.set.params)
        if (p->name == name) return p.get();
    return nullptr;
}

// --- property suite ---
OfxStatus pSetPointer(OfxPropertySetHandle h, const char *n, int i, void *v)
{ Val x; x.k = 4; x.p = v; P(h)->v[{n, i}] = x; return kOfxStatOK; }
OfxStatus pSetString(OfxPropertySetHandle h, const char *n, int i, const char *v)
{ Val x; x.k = 1; x.s = v ? v : ""; P(h)->v[{n, i}] = x; return kOfxStatOK; }
OfxStatus pSetDouble(OfxPropertySetHandle h, const char *n, int i, double v)
{ Val x; x.k = 3; x.d = v; P(h)->v[{n, i}] = x; return kOfxStatOK; }
OfxStatus pSetInt(OfxPropertySetHandle h, const char *n, int i, int v)
{ Val x; x.k = 2; x.i = v; P(h)->v[{n, i}] = x; return kOfxStatOK; }

const Val *find(OfxPropertySetHandle h, const char *n, int i)
{
    auto it = P(h)->v.find({n, i});
    return it == P(h)->v.end() ? nullptr : &it->second;
}

OfxStatus pGetPointer(OfxPropertySetHandle h, const char *n, int i, void **v)
{ const Val *x = find(h, n, i); *v = x ? x->p : nullptr; return kOfxStatOK; }
OfxStatus pGetString(OfxPropertySetHandle h, const char *n, int i, char **v)
{
    static const std::string kEmpty;
    const Val *x = find(h, n, i);
    *v = const_cast<char *>(x ? x->s.c_str() : kEmpty.c_str());
    return kOfxStatOK;
}
OfxStatus pGetDouble(OfxPropertySetHandle h, const char *n, int i, double *v)
{ const Val *x = find(h, n, i); *v = x ? x->d : 0.0; return kOfxStatOK; }
OfxStatus pGetInt(OfxPropertySetHandle h, const char *n, int i, int *v)
{ const Val *x = find(h, n, i); *v = x ? x->i : 0; return kOfxStatOK; }

OfxPropertySuiteV1 gProps;

// --- parameter suite ---
OfxStatus parDefine(OfxParamSetHandle ps, const char *type, const char *name, OfxPropertySetHandle *out)
{
    FakeSet *s = reinterpret_cast<FakeSet *>(ps);
    s->params.emplace_back(new FakeParam());
    FakeParam *p = s->params.back().get();
    p->name = name;
    pSetString(H(&p->props), kOfxParamPropType, 0, type);
    *out = H(&p->props);
    return kOfxStatOK;
}
OfxStatus parGetHandle(OfxParamSetHandle, const char *name, OfxParamHandle *h, OfxPropertySetHandle *)
{
    FakeParam *p = findParam(name);
    if (!p) return kOfxStatErrUnknown;
    *h = reinterpret_cast<OfxParamHandle>(p);
    return kOfxStatOK;
}
OfxStatus parGetPropSet(OfxParamHandle h, OfxPropertySetHandle *out)
{ *out = H(&reinterpret_cast<FakeParam *>(h)->props); return kOfxStatOK; }

// Like a real host: the value comes back in the type the parameter declares,
// taken from its default. The type decides how many outputs there are.
OfxStatus parGetValueAtTime(OfxParamHandle h, OfxTime time, ...)
{
    (void) time;
    FakeProps *fp = &reinterpret_cast<FakeParam *>(h)->props;
    const std::string type = find(H(fp), kOfxParamPropType, 0)->s;
    va_list ap;
    va_start(ap, time);
    if (type == kOfxParamTypeInteger || type == kOfxParamTypeBoolean || type == kOfxParamTypeChoice) {
        int *o = va_arg(ap, int *);
        *o = find(H(fp), kOfxParamPropDefault, 0)->i;
    } else if (type == kOfxParamTypeDouble) {
        double *o = va_arg(ap, double *);
        *o = find(H(fp), kOfxParamPropDefault, 0)->d;
    }
    va_end(ap);
    return kOfxStatOK;
}
OfxParameterSuiteV1 gParams;

// --- image effect suite ---
OfxStatus effGetPropSet(OfxImageEffectHandle, OfxPropertySetHandle *o)
{ *o = H(&gEffect.props); return kOfxStatOK; }
OfxStatus effGetParamSet(OfxImageEffectHandle, OfxParamSetHandle *o)
{ *o = reinterpret_cast<OfxParamSetHandle>(&gEffect.set); return kOfxStatOK; }
OfxStatus effClipDefine(OfxImageEffectHandle, const char *name, OfxPropertySetHandle *o)
{
    auto &slot = gEffect.clips[name];
    if (!slot) slot.reset(new FakeClip());
    *o = H(&slot->props);
    return kOfxStatOK;
}
OfxStatus effClipGetHandle(OfxImageEffectHandle, const char *name, OfxImageClipHandle *c, OfxPropertySetHandle *)
{
    auto it = gEffect.clips.find(name);
    if (it == gEffect.clips.end()) return kOfxStatErrUnknown;
    *c = reinterpret_cast<OfxImageClipHandle>(it->second.get());
    return kOfxStatOK;
}
OfxStatus effClipGetImage(OfxImageClipHandle c, OfxTime, const OfxRectD *, OfxPropertySetHandle *img)
{
    *img = H(&reinterpret_cast<FakeClip *>(c)->image);
    return kOfxStatOK;
}
OfxStatus effClipReleaseImage(OfxPropertySetHandle) { return kOfxStatOK; }
OfxImageEffectSuiteV1 gEffectSuite;

// --- host ---
const void *fetchSuite(OfxPropertySetHandle, const char *name, int)
{
    if (!strcmp(name, kOfxImageEffectSuite)) return &gEffectSuite;
    if (!strcmp(name, kOfxPropertySuite)) return &gProps;
    if (!strcmp(name, kOfxParameterSuite)) return &gParams;
    return nullptr;
}

void wireFakeHost()
{
    gProps.propSetPointer = pSetPointer;
    gProps.propSetString = pSetString;
    gProps.propSetDouble = pSetDouble;
    gProps.propSetInt = pSetInt;
    gProps.propGetPointer = pGetPointer;
    gProps.propGetString = pGetString;
    gProps.propGetDouble = pGetDouble;
    gProps.propGetInt = pGetInt;
    gParams.paramDefine = parDefine;
    gParams.paramGetHandle = parGetHandle;
    gParams.paramGetPropertySet = parGetPropSet;
    gParams.paramGetValueAtTime = parGetValueAtTime;
    gEffectSuite.getPropertySet = effGetPropSet;
    gEffectSuite.getParamSet = effGetParamSet;
    gEffectSuite.clipDefine = effClipDefine;
    gEffectSuite.clipGetHandle = effClipGetHandle;
    gEffectSuite.clipGetImage = effClipGetImage;
    gEffectSuite.clipReleaseImage = effClipReleaseImage;
    gFakeHost.host = H(&gHostProps);
    gFakeHost.fetchSuite = fetchSuite;
}

// ---------------------------------------------------------------------------
// Checks
// ---------------------------------------------------------------------------
int gFailures = 0;
int gChecks = 0;

void check(bool ok, const char *what)
{
    ++gChecks;
    if (!ok) {
        ++gFailures;
        std::printf("FAIL: %s\n", what);
    }
}

// One image for a clip: its pixels, bounds, row stride and depth.
struct Image {
    std::vector<unsigned char> bytes;
    int bounds[4] = { 0, 0, 0, 0 };
    int rowBytes = 0;
    const char *depth = kOfxBitDepthByte;
};

void attach(FakeClip &clip, Image &img)
{
    pSetPointer(H(&clip.image), kOfxImagePropData, 0, img.bytes.data());
    for (int i = 0; i < 4; ++i)
        pSetInt(H(&clip.image), kOfxImagePropBounds, i, img.bounds[i]);
    pSetInt(H(&clip.image), kOfxImagePropRowBytes, 0, img.rowBytes);
    pSetString(H(&clip.image), kOfxImageEffectPropPixelDepth, 0, img.depth);
}

OfxStatus runAction(OfxPlugin *plugin, const char *action, const void *handle,
                    OfxPropertySetHandle inArgs)
{
    return plugin->mainEntry(action, handle, inArgs, nullptr);
}

// Renders src into dst over the window at the given Opacity, and returns the status.
OfxStatus renderWith(Image &src, Image &dst, const int window[4], double opacity)
{
    OfxPlugin *plugin = OfxGetPlugin(0);
    attach(*gEffect.clips[kOfxImageEffectSimpleSourceClipName], src);
    attach(*gEffect.clips[kOfxImageEffectOutputClipName], dst);
    FakeParam *op = findParam("opacity");
    if (op) pSetDouble(H(&op->props), kOfxParamPropDefault, 0, opacity);
    pSetDouble(H(&gInArgs), kOfxPropTime, 0, 1.0);
    for (int i = 0; i < 4; ++i)
        pSetInt(H(&gInArgs), kOfxImageEffectPropRenderWindow, i, window[i]);
    return runAction(plugin, kOfxImageEffectActionRender,
                     reinterpret_cast<OfxImageEffectHandle>(&gEffect), H(&gInArgs));
}

Image makeImage(int x1, int y1, int x2, int y2, const char *depth, unsigned char fill)
{
    Image img;
    const int bpp = std::strcmp(depth, kOfxBitDepthFloat) == 0 ? 16
                  : std::strcmp(depth, kOfxBitDepthShort) == 0 ? 8 : 4;
    img.bounds[0] = x1; img.bounds[1] = y1; img.bounds[2] = x2; img.bounds[3] = y2;
    img.rowBytes = (x2 - x1) * bpp;
    img.depth = depth;
    img.bytes.assign(static_cast<size_t>(img.rowBytes) * static_cast<size_t>(y2 - y1), fill);
    return img;
}

// Every pixel of a byte image, read as channel values.
template <typename T>
T pixelAt(const Image &img, int x, int y, int channel, int bpp)
{
    const size_t off = static_cast<size_t>(y - img.bounds[1]) * static_cast<size_t>(img.rowBytes)
                     + static_cast<size_t>(x - img.bounds[0]) * static_cast<size_t>(bpp)
                     + static_cast<size_t>(channel) * sizeof(T);
    T v;
    std::memcpy(&v, img.bytes.data() + off, sizeof(T));
    return v;
}

void testIdentity()
{
    OfxPlugin *plugin = OfxGetPlugin(0);
    check(plugin != nullptr, "OfxGetPlugin(0) returns a plugin");
    check(OfxGetNumberOfPlugins() == 1, "exactly one plugin");
    check(plugin && std::strcmp(plugin->pluginIdentifier, "com.BarryOFXPlugin.NewPlugin") == 0,
          "plugin identifier is com.BarryOFXPlugin.NewPlugin");
}

void testDescribeAndParams()
{
    OfxPlugin *plugin = OfxGetPlugin(0);
    plugin->setHost(&gFakeHost);
    OfxImageEffectHandle eff = reinterpret_cast<OfxImageEffectHandle>(&gEffect);
    check(runAction(plugin, kOfxActionLoad, nullptr, nullptr) == kOfxStatOK, "Load returns OK");
    check(runAction(plugin, kOfxActionDescribe, eff, nullptr) == kOfxStatOK, "Describe returns OK");
    check(runAction(plugin, kOfxActionCreateInstance, eff, nullptr) == kOfxStatOK, "CreateInstance returns OK");
    check(runAction(plugin, kOfxImageEffectActionDescribeInContext, eff, H(&gInArgs)) == kOfxStatOK,
          "DescribeInContext returns OK");
    check(gEffect.clips.count(kOfxImageEffectSimpleSourceClipName) == 1, "source clip is defined");
    check(gEffect.clips.count(kOfxImageEffectOutputClipName) == 1, "output clip is defined");

    FakeParam *op = findParam("opacity");
    check(op != nullptr, "the opacity parameter exists");
    if (op) {
        const Val *def = find(H(&op->props), kOfxParamPropDefault, 0);
        check(def && def->d == 100.0, "opacity defaults to 100");
    }
    check(runAction(plugin, kOfxActionDestroyInstance, eff, nullptr) == kOfxStatOK, "DestroyInstance returns OK");
}

void testRenderDepths()
{
    const int window[4] = { 0, 0, 4, 2 };

    // Byte: 200 at 50% becomes 100.
    {
        Image src = makeImage(0, 0, 4, 2, kOfxBitDepthByte, 200);
        Image dst = makeImage(0, 0, 4, 2, kOfxBitDepthByte, 0);
        check(renderWith(src, dst, window, 50.0) == kOfxStatOK, "Byte render returns OK");
        bool ok = true;
        for (int y = 0; y < 2; ++y) for (int x = 0; x < 4; ++x) for (int c = 0; c < 4; ++c)
            ok = ok && pixelAt<unsigned char>(dst, x, y, c, 4) == 100;
        check(ok, "Byte: 200 at 50% opacity is 100 on every channel");
    }
    // Short: 40000 at 50% becomes 20000.
    {
        Image src = makeImage(0, 0, 4, 2, kOfxBitDepthShort, 0);
        for (size_t i = 0; i + 1 < src.bytes.size(); i += 2) {
            const std::uint16_t v = 40000;
            std::memcpy(src.bytes.data() + i, &v, 2);
        }
        Image dst = makeImage(0, 0, 4, 2, kOfxBitDepthShort, 0);
        check(renderWith(src, dst, window, 50.0) == kOfxStatOK, "Short render returns OK");
        check(pixelAt<std::uint16_t>(dst, 1, 1, 2, 8) == 20000, "Short: 40000 at 50% opacity is 20000");
    }
    // Float: 0.8 at 50% becomes 0.4.
    {
        Image src = makeImage(0, 0, 4, 2, kOfxBitDepthFloat, 0);
        for (size_t i = 0; i + 3 < src.bytes.size(); i += 4) {
            const float v = 0.8f;
            std::memcpy(src.bytes.data() + i, &v, 4);
        }
        Image dst = makeImage(0, 0, 4, 2, kOfxBitDepthFloat, 0);
        check(renderWith(src, dst, window, 50.0) == kOfxStatOK, "Float render returns OK");
        check(std::fabs(pixelAt<float>(dst, 3, 0, 0, 16) - 0.4f) < 1e-6f, "Float: 0.8 at 50% opacity is 0.4");
    }
    // A smaller source: pixels outside it are transparent, inside it are scaled.
    {
        Image src = makeImage(1, 0, 3, 2, kOfxBitDepthByte, 200);
        Image dst = makeImage(0, 0, 4, 2, kOfxBitDepthByte, 255);
        check(renderWith(src, dst, window, 100.0) == kOfxStatOK, "partial source render returns OK");
        check(pixelAt<unsigned char>(dst, 0, 0, 0, 4) == 0, "outside the source: transparent");
        check(pixelAt<unsigned char>(dst, 1, 0, 0, 4) == 200, "inside the source at 100%: unchanged");
    }
}

void testPixelMath()
{
    check(pixelmath::opacityFactor(50.0) == 0.5f, "opacityFactor(50) is 0.5");
    check(pixelmath::opacityFactor(-10.0) == 0.0f, "opacityFactor clamps below 0");
    check(pixelmath::opacityFactor(250.0) == 1.0f, "opacityFactor clamps above 100");
    check(pixelmath::scaleByte(255, 1.0f) == 255, "scaleByte keeps full value");
    check(pixelmath::scaleByte(255, 2.0f) == 255, "scaleByte clamps at 255");
}

} // namespace

int main()
{
    wireFakeHost();
    testPixelMath();
    testIdentity();
    testDescribeAndParams();
    testRenderDepths();
    std::printf("%d checks, %d failures\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
