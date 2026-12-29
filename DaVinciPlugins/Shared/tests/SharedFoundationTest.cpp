// SharedFoundationTest.cpp
// ---------------------------------------------------------------------------
// Self-checks for Shared/include/barry/*.h.
//
// Why a fake host: the shared layer is the part every plugin depends on, and
// the three plugins' own tests cannot see it. These checks run in CI on every
// push, with no DaVinci Resolve, no GPU and no real host.
//
// The fake is deliberately small. It implements only the suite members the
// shared code calls, and it answers paramGetValueAtTime the way a real host
// does: with the parameter's default when there are no keyframes. That last
// detail matters — a fake that always returned zero would hide a helper that
// never actually reads anything.
//
// Build: see Shared/CMakeLists.txt. Needs the OpenFX headers, so it is only
// added when BARRY_BUILD_PLUGINS is ON.
// ---------------------------------------------------------------------------

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "barry/FrameGeometry.h"
#include "barry/HostSuites.h"
#include "barry/Logger.h"
#include "barry/ParamDefs.h"
#include "barry/ParamValues.h"
#include "barry/PixelFormat.h"
#include "barry/Props.h"
#include "barry/Status.h"

namespace {

int g_checks = 0;
int g_failures = 0;

void check(bool condition, const char *what, int line)
{
    ++g_checks;
    if (!condition) {
        ++g_failures;
        std::printf("FAIL line %d: %s\n", line, what);
    }
}

#define CHECK(expr) ::check((expr), #expr, __LINE__)

// ---------------------------------------------------------------------------
// Fake property sets
// ---------------------------------------------------------------------------
struct FakeProps {
    std::map<std::string, std::vector<int>> ints;
    std::map<std::string, std::vector<double>> doubles;
    std::map<std::string, std::vector<std::string>> strings;
};

struct FakeParam {
    std::string name;
    std::string type;
    FakeProps props;
    int intValue = 0;
    double doubleValue = 0.0;
    double rgb[3] = { 0.0, 0.0, 0.0 };
    std::string stringValue;
};

struct FakeParamSet {
    std::vector<std::unique_ptr<FakeParam>> params;
};

struct FakeEffect {
    std::unique_ptr<FakeProps> props;
    std::vector<std::unique_ptr<FakeProps>> clips;
};

// OFX handles are pointers to opaque structs, so the fake objects stand in for
// them and are cast back at the boundary.
FakeProps* asProps(OfxPropertySetHandle h) { return reinterpret_cast<FakeProps*>(h); }
FakeParamSet* asParamSet(OfxParamSetHandle h) { return reinterpret_cast<FakeParamSet*>(h); }
FakeParam* asParam(OfxParamHandle h) { return reinterpret_cast<FakeParam*>(h); }
OfxPropertySetHandle asHandle(FakeProps& f)
{
    return reinterpret_cast<OfxPropertySetHandle>(&f);
}

void grow(std::vector<int>& v, int i) { if (static_cast<int>(v.size()) <= i) v.resize(i + 1, 0); }
void grow(std::vector<double>& v, int i) { if (static_cast<int>(v.size()) <= i) v.resize(i + 1, 0.0); }
void grow(std::vector<std::string>& v, int i) { if (static_cast<int>(v.size()) <= i) v.resize(i + 1); }

// --- property suite --------------------------------------------------------
OfxStatus pSetInt(OfxPropertySetHandle h, const char* p, int i, int v)
{
    auto& vec = asProps(h)->ints[p];
    grow(vec, i);
    vec[static_cast<std::size_t>(i)] = v;
    return kOfxStatOK;
}
OfxStatus pSetDouble(OfxPropertySetHandle h, const char* p, int i, double v)
{
    auto& vec = asProps(h)->doubles[p];
    grow(vec, i);
    vec[static_cast<std::size_t>(i)] = v;
    return kOfxStatOK;
}
OfxStatus pSetDoubleN(OfxPropertySetHandle h, const char* p, int n, const double* v)
{
    for (int i = 0; i < n; ++i) {
        pSetDouble(h, p, i, v[i]);
    }
    return kOfxStatOK;
}
OfxStatus pSetString(OfxPropertySetHandle h, const char* p, int i, const char* v)
{
    auto& vec = asProps(h)->strings[p];
    grow(vec, i);
    vec[static_cast<std::size_t>(i)] = v != nullptr ? v : "";
    return kOfxStatOK;
}
OfxStatus pSetStringN(OfxPropertySetHandle h, const char* p, int n, const char* const* v)
{
    for (int i = 0; i < n; ++i) {
        pSetString(h, p, i, v[i]);
    }
    return kOfxStatOK;
}
OfxStatus pSetPointer(OfxPropertySetHandle, const char*, int, void*) { return kOfxStatOK; }
OfxStatus pReset(OfxPropertySetHandle, const char*) { return kOfxStatOK; }

OfxStatus pGetInt(OfxPropertySetHandle h, const char* p, int i, int* out)
{
    FakeProps* f = asProps(h);
    auto it = f->ints.find(p);
    if (it == f->ints.end() || i >= static_cast<int>(it->second.size())) {
        return kOfxStatErrUnknown;
    }
    *out = it->second[static_cast<std::size_t>(i)];
    return kOfxStatOK;
}
OfxStatus pGetIntN(OfxPropertySetHandle h, const char* p, int n, int* out)
{
    for (int i = 0; i < n; ++i) {
        if (pGetInt(h, p, i, &out[i]) != kOfxStatOK) {
            return kOfxStatErrUnknown;
        }
    }
    return kOfxStatOK;
}
OfxStatus pGetDouble(OfxPropertySetHandle h, const char* p, int i, double* out)
{
    FakeProps* f = asProps(h);
    auto it = f->doubles.find(p);
    if (it == f->doubles.end() || i >= static_cast<int>(it->second.size())) {
        return kOfxStatErrUnknown;
    }
    *out = it->second[static_cast<std::size_t>(i)];
    return kOfxStatOK;
}
OfxStatus pGetDoubleN(OfxPropertySetHandle h, const char* p, int n, double* out)
{
    for (int i = 0; i < n; ++i) {
        if (pGetDouble(h, p, i, &out[i]) != kOfxStatOK) {
            return kOfxStatErrUnknown;
        }
    }
    return kOfxStatOK;
}
OfxStatus pGetString(OfxPropertySetHandle h, const char* p, int i, char** out)
{
    FakeProps* f = asProps(h);
    auto it = f->strings.find(p);
    if (it == f->strings.end() || i >= static_cast<int>(it->second.size())) {
        return kOfxStatErrUnknown;
    }
    *out = const_cast<char*>(it->second[static_cast<std::size_t>(i)].c_str());
    return kOfxStatOK;
}
OfxStatus pGetPointer(OfxPropertySetHandle, const char*, int, void** out)
{
    *out = nullptr;
    return kOfxStatErrUnknown;
}
OfxStatus pGetDimension(OfxPropertySetHandle h, const char* p, int* n)
{
    *n = 0;
    FakeProps* f = asProps(h);
    auto a = f->ints.find(p);
    if (a != f->ints.end()) { *n = static_cast<int>(a->second.size()); }
    auto b = f->doubles.find(p);
    if (b != f->doubles.end()) { *n = static_cast<int>(b->second.size()); }
    auto c = f->strings.find(p);
    if (c != f->strings.end()) { *n = static_cast<int>(c->second.size()); }
    return kOfxStatOK;
}

OfxPropertySuiteV1& propSuite()
{
    static OfxPropertySuiteV1 s = [] {
        OfxPropertySuiteV1 t = {};
        t.propSetInt = pSetInt;
        t.propSetDouble = pSetDouble;
        t.propSetDoubleN = pSetDoubleN;
        t.propSetString = pSetString;
        t.propSetStringN = pSetStringN;
        t.propSetPointer = pSetPointer;
        t.propReset = pReset;
        t.propGetInt = pGetInt;
        t.propGetIntN = pGetIntN;
        t.propGetDouble = pGetDouble;
        t.propGetDoubleN = pGetDoubleN;
        t.propGetString = pGetString;
        t.propGetPointer = pGetPointer;
        t.propGetDimension = pGetDimension;
        return t;
    }();
    return s;
}

// --- parameter suite -------------------------------------------------------
FakeParam* findParam(FakeParamSet* ps, const char* name)
{
    for (const auto& p : ps->params) {
        if (p->name == name) {
            return p.get();
        }
    }
    return nullptr;
}

OfxStatus mDefine(OfxParamSetHandle h, const char* type, const char* name,
                  OfxPropertySetHandle* out)
{
    FakeParamSet* ps = asParamSet(h);
    if (findParam(ps, name) != nullptr) {
        return kOfxStatErrExists;
    }
    auto p = std::make_unique<FakeParam>();
    p->name = name;
    p->type = type;
    // A real host publishes the type; ParamValues::type() relies on it.
    p->props.strings[kOfxParamPropType].push_back(type);
    *out = asHandle(p->props);
    ps->params.push_back(std::move(p));
    return kOfxStatOK;
}
OfxStatus mGetHandle(OfxParamSetHandle h, const char* name, OfxParamHandle* out,
                     OfxPropertySetHandle* props)
{
    FakeParam* p = findParam(asParamSet(h), name);
    if (p == nullptr) {
        return kOfxStatErrUnknown;
    }
    *out = reinterpret_cast<OfxParamHandle>(p);
    if (props != nullptr) {
        *props = asHandle(p->props);
    }
    return kOfxStatOK;
}
OfxStatus mGetPropSet(OfxParamHandle h, OfxPropertySetHandle* out)
{
    *out = asHandle(asParam(h)->props);
    return kOfxStatOK;
}
OfxStatus mGetNumKeys(OfxParamHandle, unsigned int* n)
{
    *n = 0;
    return kOfxStatOK;
}

// Variadic, like the real suite: dispatch on the parameter's stored type.
OfxStatus mGetValueAtTime(OfxParamHandle h, OfxTime t, ...)
{
    FakeParam* p = asParam(h);
    va_list ap;
    va_start(ap, t);
    OfxStatus st = kOfxStatOK;
    auto defaultInt = [p](int fallback) {
        auto it = p->props.ints.find(kOfxParamPropDefault);
        return it == p->props.ints.end() ? fallback : it->second[0];
    };
    auto defaultDouble = [p](double fallback) {
        auto it = p->props.doubles.find(kOfxParamPropDefault);
        return it == p->props.doubles.end() ? fallback : it->second[0];
    };
    if (p->type == kOfxParamTypeBoolean || p->type == kOfxParamTypeInteger ||
        p->type == kOfxParamTypeChoice) {
        *va_arg(ap, int*) = defaultInt(p->intValue);
    } else if (p->type == kOfxParamTypeDouble) {
        *va_arg(ap, double*) = defaultDouble(p->doubleValue);
    } else if (p->type == kOfxParamTypeRGB) {
        auto it = p->props.doubles.find(kOfxParamPropDefault);
        if (it != p->props.doubles.end() && it->second.size() >= 3) {
            *va_arg(ap, double*) = it->second[0];
            *va_arg(ap, double*) = it->second[1];
            *va_arg(ap, double*) = it->second[2];
        } else {
            *va_arg(ap, double*) = p->rgb[0];
            *va_arg(ap, double*) = p->rgb[1];
            *va_arg(ap, double*) = p->rgb[2];
        }
    } else if (p->type == kOfxParamTypeString || p->type == kOfxParamTypeStrChoice) {
        auto it = p->props.strings.find(kOfxParamPropDefault);
        *va_arg(ap, char**) = const_cast<char*>(it == p->props.strings.end()
                                                     ? p->stringValue.c_str()
                                                     : it->second[0].c_str());
    } else {
        st = kOfxStatErrUnsupported;
    }
    va_end(ap);
    return st;
}
OfxStatus mSetValueAtTime(OfxParamHandle h, OfxTime t, ...)
{
    FakeParam* p = asParam(h);
    va_list ap;
    va_start(ap, t);
    OfxStatus st = kOfxStatOK;
    // A real host's paramSetValueAtTime creates a keyframe, which then wins over
    // the default, so record the write as a one-entry default.
    if (p->type == kOfxParamTypeBoolean || p->type == kOfxParamTypeInteger ||
        p->type == kOfxParamTypeChoice) {
        p->intValue = va_arg(ap, int);
        p->props.ints[kOfxParamPropDefault].assign(1, p->intValue);
    } else if (p->type == kOfxParamTypeDouble) {
        p->doubleValue = va_arg(ap, double);
        p->props.doubles[kOfxParamPropDefault].assign(1, p->doubleValue);
    } else if (p->type == kOfxParamTypeString || p->type == kOfxParamTypeStrChoice) {
        const char* v = va_arg(ap, const char*);
        p->stringValue = v != nullptr ? v : "";
        p->props.strings[kOfxParamPropDefault].assign(1, p->stringValue);
    } else {
        st = kOfxStatErrUnsupported;
    }
    va_end(ap);
    return st;
}

OfxParameterSuiteV1& paramSuite()
{
    static OfxParameterSuiteV1 s = [] {
        OfxParameterSuiteV1 t = {};
        t.paramDefine = mDefine;
        t.paramGetHandle = mGetHandle;
        t.paramGetPropertySet = mGetPropSet;
        t.paramGetValueAtTime = mGetValueAtTime;
        t.paramSetValueAtTime = mSetValueAtTime;
        t.paramGetNumKeys = mGetNumKeys;
        return t;
    }();
    return s;
}

FakeParamSet& paramSet()
{
    static FakeParamSet s;
    return s;
}

// --- effect suite (only what HostSuites and FrameGeometry touch) -----------
OfxStatus eClipDefine(OfxImageEffectHandle h, const char*, OfxPropertySetHandle* out)
{
    auto* e = reinterpret_cast<FakeEffect*>(h);
    e->clips.push_back(std::make_unique<FakeProps>());
    *out = asHandle(*e->clips.back());
    return kOfxStatOK;
}
OfxStatus eGetParamSet(OfxImageEffectHandle, OfxParamSetHandle* out)
{
    *out = reinterpret_cast<OfxParamSetHandle>(&paramSet());
    return kOfxStatOK;
}
OfxStatus eGetPropertySet(OfxImageEffectHandle h, OfxPropertySetHandle* out)
{
    auto* e = reinterpret_cast<FakeEffect*>(h);
    if (!e->props) {
        e->props = std::make_unique<FakeProps>();
    }
    *out = asHandle(*e->props);
    return kOfxStatOK;
}

OfxImageEffectSuiteV1& effectSuite()
{
    static OfxImageEffectSuiteV1 s = [] {
        OfxImageEffectSuiteV1 t = {};
        t.clipDefine = eClipDefine;
        t.getParamSet = eGetParamSet;
        t.getPropertySet = eGetPropertySet;
        return t;
    }();
    return s;
}

// A file-scope fetch function: a lambda with captures cannot convert to the
// function pointer OfxHost::fetchSuite requires.
struct FakeSuites {
    OfxPropertySuiteV1 props;
    OfxParameterSuiteV1 params;
    OfxImageEffectSuiteV1 effect;
};

// Static lifetime: the fetch function outlives any single test.
FakeSuites& fakeSuites()
{
    static FakeSuites s = [] {
        FakeSuites t = {};
        t.props = propSuite();
        t.params = paramSuite();
        t.effect = effectSuite();
        return t;
    }();
    return s;
}

FakeSuites* g_fakeSuites = nullptr;

const void* fakeFetch(OfxPropertySetHandle, const char* name, int)
{
    if (g_fakeSuites == nullptr) {
        return nullptr;
    }
    if (std::strcmp(name, kOfxPropertySuite) == 0) { return &g_fakeSuites->props; }
    if (std::strcmp(name, kOfxParameterSuite) == 0) { return &g_fakeSuites->params; }
    if (std::strcmp(name, kOfxImageEffectSuite) == 0) { return &g_fakeSuites->effect; }
    return nullptr;
}

// ---------------------------------------------------------------------------
// Checks
// ---------------------------------------------------------------------------
void testPixelFormat()
{
    CHECK(barry::pixelBytes(barry::BitDepth::Float, barry::ComponentSet::RGBA) == 16);
    CHECK(barry::pixelBytes(barry::BitDepth::Short, barry::ComponentSet::RGBA) == 8);
    CHECK(barry::pixelBytes(barry::BitDepth::Byte, barry::ComponentSet::RGBA) == 4);
    CHECK(barry::pixelBytes(barry::BitDepth::Half, barry::ComponentSet::RGB) == 6);
    CHECK(barry::pixelBytes(barry::BitDepth::None, barry::ComponentSet::RGBA) == 0);
    CHECK(barry::componentCount(barry::ComponentSet::Alpha) == 1);
    CHECK(barry::usable(barry::BitDepth::Float, barry::ComponentSet::RGBA));
    CHECK(!barry::usable(barry::BitDepth::None, barry::ComponentSet::RGBA));
    CHECK(std::strcmp(barry::bitDepthName(barry::BitDepth::Half), "Half") == 0);
    CHECK(std::strcmp(barry::componentSetName(barry::ComponentSet::RGB), "RGB") == 0);
    CHECK(std::strcmp(barry::bitDepthOfxName(barry::BitDepth::Float), "OfxBitDepthFloat") == 0);
}

void testStatus()
{
    CHECK(std::strcmp(barry::statusName(kOfxStatOK), "Ok") == 0);
    CHECK(std::strcmp(barry::statusName(kOfxStatErrMissingHostFeature),
                      "ErrMissingHostFeature") == 0);
    CHECK(std::strcmp(barry::statusName(kOfxStatReplyDefault), "ReplyDefault") == 0);
    CHECK(std::strcmp(barry::statusName(static_cast<OfxStatus>(9999)), "Unknown") == 0);
}

void testLogger()
{
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "barry-shared-foundation-test.log";
    std::error_code ec;
    std::filesystem::remove(path, ec);

    barry::Logger::instance().setFilePath(path.string());
    barry::Logger::instance().setLevel(barry::LogLevel::Info);
    barry::Logger::instance().setContext("test");
    barryLogError("error line");
    barryLogInfo("info line %d", 42);
    barryLogVerbose("verbose line");            // filtered out at Info
    barry::Logger::instance().traceAction("kOfxActionRender");
    barry::Logger::instance().setLevel(barry::LogLevel::Off);
    barryLogError("never written");

    FILE* f = std::fopen(path.string().c_str(), "r");
    CHECK(f != nullptr);
    if (f != nullptr) {
        std::string all;
        char buf[512];
        while (std::fgets(buf, sizeof(buf), f) != nullptr) {
            all += buf;
        }
        std::fclose(f);
        CHECK(all.find("ERROR") != std::string::npos);
        CHECK(all.find("error line") != std::string::npos);
        CHECK(all.find("info line 42") != std::string::npos);
        CHECK(all.find("[test]") != std::string::npos);
        CHECK(all.find("verbose line") == std::string::npos);
        CHECK(all.find("never written") == std::string::npos);
    }
    std::filesystem::remove(path, ec);

    barry::Logger::instance().setFilePath("");
    barry::Logger::instance().setLevel(barry::LogLevel::Error);
    barry::Logger::instance().setContext("");
}

void testHostSuites()
{
    barry::HostSuites empty;
    CHECK(!empty.required());
    CHECK(empty.empty());

    FakeSuites& fake = fakeSuites();
    g_fakeSuites = &fake;

    OfxHost host = {};
    host.fetchSuite = fakeFetch;

    barry::HostSuites suites;
    CHECK(suites.fetch(&host));
    CHECK(suites.required());
    CHECK(suites.props == &fake.props);
    CHECK(suites.params == &fake.params);
    CHECK(suites.effect == &fake.effect);
    CHECK(suites.draw == nullptr);              // not offered, so tolerated
    CHECK(suites.interact == nullptr);

    suites.clear();
    CHECK(!suites.required());
    CHECK(suites.empty());

    // A host that offers nothing must not look ready: Load reports
    // kOfxStatErrMissingHostFeature, and the plugin is unloaded.
    g_fakeSuites = nullptr;
    barry::HostSuites bare;
    CHECK(!bare.fetch(&host));
    CHECK(!bare.required());

    g_fakeSuites = &fake;
}

void testProps()
{
    FakeProps fake;
    barry::Props p(&propSuite(), asHandle(fake));
    CHECK(p.valid());

    // An absent property yields the caller's default, never a crash.
    CHECK(p.getInt("missing", 0, 7) == 7);
    CHECK(p.getDouble("missing", 0, 1.5) == 1.5);
    CHECK(p.getString("missing", 0).empty());
    CHECK(p.getPointer("missing", 0) == nullptr);
    CHECK(p.dimension("missing") == 0);

    p.setInt("n", 0, 5);
    CHECK(p.getInt("n", 0, 0) == 5);
    p.setInt("n", 3, 9);                        // grows the dimension
    CHECK(p.dimension("n") == 4);
    CHECK(p.getInt("n", 2, 0) == 0);

    p.setDouble2("pt", 1.5, -2.5);
    CHECK(p.getDouble("pt", 0, 0.0) == 1.5);
    CHECK(p.getDouble("pt", 1, 0.0) == -2.5);

    p.setString("s", 0, "hello");
    CHECK(p.getString("s", 0) == "hello");
    p.setString("null", 0, nullptr);
    CHECK(p.getString("null", 0).empty());

    p.setStringN("list", { "a", "b", "c" });
    CHECK(p.dimension("list") == 3);
    const std::vector<std::string> list = p.getStringList("list");
    CHECK(list.size() == 3 && list[2] == "c");

    for (int i = 0; i < 4; ++i) {
        p.setInt("rect", i, i + 1);
    }
    const OfxRectI rect = p.getRectI("rect");
    CHECK(rect.x1 == 1 && rect.y1 == 2 && rect.x2 == 3 && rect.y2 == 4);
    CHECK(p.getRectI("missing").x1 == 0);

    const OfxPointD point = p.getPointD("pt");
    CHECK(point.x == 1.5 && point.y == -2.5);
    CHECK(p.getPointD("missing").x == 1.0);

    // A default-constructed Props is inert but safe.
    CHECK(!barry::Props().valid());
    CHECK(barry::Props().getInt("x", 0, 3) == 3);
    CHECK(barry::Props().getString("x", 0).empty());
}

void testParamDefsAndValues()
{
    FakeParamSet set;
    barry::ParamDefs d(&paramSuite(), &propSuite(), reinterpret_cast<OfxParamSetHandle>(&set));
    CHECK(d.valid());

    d.boolBox("fillOn", "Fill", 1);
    d.group("fillGroup", "Fill settings", 1);
    d.real("opacity", "Opacity (%)", 100.0, 0.0, 100.0, 0.0, 100.0, "fillGroup");
    d.integer("dashCount", "Dash count", 24, 1, 200, 1, 80);
    d.choice("fillType", "Fill type", { "None", "Solid", "Gradient" }, 1, "fillGroup");
    d.strChoice("mode", "Mode", { "A", "B" }, 0);
    d.rgb("fillColor", "Fill colour", 0.0, 1.0, 0.0, "fillGroup");
    d.button("clearShape", "Clear shape");
    d.text("order", "Order", "");
    CHECK(d.count() == 9);

    // Definitions landed on the fake property sets.
    barry::Props fillOn(&propSuite(), asHandle(findParam(&set, "fillOn")->props));
    CHECK(fillOn.getString(kOfxPropLabel, 0) == "Fill");
    CHECK(fillOn.getInt(kOfxParamPropDefault, 0, 0) == 1);

    barry::Props group(&propSuite(), asHandle(findParam(&set, "fillGroup")->props));
    CHECK(group.getInt(kOfxParamPropGroupOpen, 0, 0) == 1);

    barry::Props opacity(&propSuite(), asHandle(findParam(&set, "opacity")->props));
    CHECK(opacity.getString(kOfxParamPropParent, 0) == "fillGroup");
    CHECK(opacity.getDouble(kOfxParamPropDefault, 0, 0.0) == 100.0);
    CHECK(opacity.getDouble(kOfxParamPropMin, 0, 99.0) == 0.0);
    CHECK(opacity.getDouble(kOfxParamPropMax, 0, -1.0) == 100.0);
    CHECK(opacity.getDouble(kOfxParamPropDisplayMax, 0, 0.0) == 100.0);

    barry::Props choiceProps(&propSuite(), asHandle(findParam(&set, "fillType")->props));
    CHECK(choiceProps.getString(kOfxParamPropChoiceOption, 0) == "None");
    CHECK(choiceProps.getString(kOfxParamPropChoiceOption, 2) == "Gradient");
    CHECK(choiceProps.dimension(kOfxParamPropChoiceOption) == 3);
    CHECK(choiceProps.getInt(kOfxParamPropDefault, 0, 0) == 1);

    // RGB carries defaults only; a range is the caller's choice.
    barry::Props colour(&propSuite(), asHandle(findParam(&set, "fillColor")->props));
    CHECK(colour.getDouble(kOfxParamPropDefault, 0, 0.0) == 0.0);
    CHECK(colour.getDouble(kOfxParamPropDefault, 1, 0.0) == 1.0);
    CHECK(colour.getDouble(kOfxParamPropDefault, 2, 0.0) == 0.0);
    CHECK(colour.dimension(kOfxParamPropMin) == 0);

    // Text parameters are persistent, single-line strings.
    barry::Props order(&propSuite(), asHandle(findParam(&set, "order")->props));
    CHECK(order.getString(kOfxParamPropStringMode, 0) == std::string(kOfxParamStringIsSingleLine));
    CHECK(order.getInt(kOfxParamPropPersistant, 0, 0) == 1);

    // --- values ------------------------------------------------------------
    const barry::ParamValues pv(&paramSuite(), &propSuite(),
                                reinterpret_cast<OfxParamSetHandle>(&set), 10.0);
    CHECK(pv.valid());
    CHECK(pv.time() == 10.0);

    // Present values come from the defaults the host would report.
    CHECK(pv.intOr("fillOn", 0) == 1);
    CHECK(pv.realOr("opacity", 0.0) == 100.0);
    CHECK(pv.boolOr("fillOn", false));
    CHECK(pv.intOr("dashCount", 0) == 24);

    // Absent parameters leave the caller's fallback alone.
    CHECK(pv.intOr("absent", 9) == 9);
    CHECK(pv.realOr("absent", 2.5) == 2.5);
    CHECK(pv.boolOr("absent", true));
    int absentInt = -1;
    CHECK(!pv.getInt("absent", absentInt));
    CHECK(absentInt == -1);                     // out untouched on failure

    int i = -1;
    CHECK(pv.getInt("dashCount", i) && i == 24);
    double dbl = -1.0;
    CHECK(pv.getDouble("opacity", dbl) && dbl == 100.0);
    double rgb[3] = { -1.0, -1.0, -1.0 };
    CHECK(pv.getRGB("fillColor", rgb) && rgb[0] == 0.0 && rgb[1] == 1.0 && rgb[2] == 0.0);
    rgb[0] = rgb[1] = rgb[2] = -1.0;
    CHECK(!pv.getRGB("absent", rgb));                     // out untouched on failure
    CHECK(rgb[0] == -1.0 && rgb[1] == -1.0 && rgb[2] == -1.0);

    // The type guard: paramGetValueAtTime is variadic, so asking a Boolean for
    // a string is undefined behaviour in the host. The helper refuses instead.
    CHECK(pv.type("fillOn") == kOfxParamTypeBoolean);
    CHECK(pv.isString("order"));
    CHECK(!pv.isString("fillOn"));
    std::string s = "unchanged";
    CHECK(!pv.getString("fillOn", s));
    CHECK(s == "unchanged");

    CHECK(!pv.hasKeys("opacity"));

    // Writes are observed by the next read, as a keyframe would be.
    CHECK(pv.setDouble("opacity", 37.5));
    CHECK(pv.realOr("opacity", 0.0) == 37.5);
    CHECK(pv.setBool("fillOn", false));
    CHECK(pv.intOr("fillOn", 1) == 0);
    CHECK(pv.setString("order", "0,1,2"));
    CHECK(pv.getString("order", s) && s == "0,1,2");
    CHECK(!pv.setString("fillOn", "x"));        // wrong type, refused
    CHECK(!pv.setInt("absent", 1));             // absent, refused
    CHECK(!pv.handle("absent"));

    // --- Inspector state helpers ------------------------------------------
    CHECK(barry::setParamHidden(&paramSuite(), &propSuite(),
                                reinterpret_cast<OfxParamSetHandle>(&set), "dashCount", true));
    CHECK(findParam(&set, "dashCount")->props.ints[kOfxParamPropSecret][0] == 1);
    CHECK(barry::setGroupOpen(&paramSuite(), &propSuite(),
                              reinterpret_cast<OfxParamSetHandle>(&set), "fillGroup", false));
    CHECK(findParam(&set, "fillGroup")->props.ints[kOfxParamPropGroupOpen][0] == 0);
    CHECK(!barry::setParamHidden(&paramSuite(), &propSuite(),
                                 reinterpret_cast<OfxParamSetHandle>(&set), "absent", true));
    CHECK(!barry::setParamHidden(nullptr, nullptr, nullptr, "x", true));
}

void testFrameGeometry()
{
    FakeProps inArgs;
    double scale[2] = { 0.0, 0.0 };

    // Absent property -> 1.0, so nothing divides by zero.
    barry::getRenderScale(&propSuite(), asHandle(inArgs), scale);
    CHECK(scale[0] == 1.0 && scale[1] == 1.0);
    barry::getRenderScale(nullptr, nullptr, scale);
    CHECK(scale[0] == 1.0 && scale[1] == 1.0);

    FakeProps zeroScale;
    propSuite().propSetDouble(asHandle(zeroScale), kOfxImageEffectPropRenderScale, 0, 0.0);
    propSuite().propSetDouble(asHandle(zeroScale), kOfxImageEffectPropRenderScale, 1, -3.0);
    barry::getRenderScale(&propSuite(), asHandle(zeroScale), scale);
    CHECK(scale[0] == 1.0 && scale[1] == 1.0);

    FakeProps half;
    propSuite().propSetDouble(asHandle(half), kOfxImageEffectPropRenderScale, 0, 0.5);
    propSuite().propSetDouble(asHandle(half), kOfxImageEffectPropRenderScale, 1, 0.25);
    barry::getRenderScale(&propSuite(), asHandle(half), scale);
    CHECK(scale[0] == 0.5 && scale[1] == 0.25);

    // No suites at all -> neutral, no crash.
    double extent[2] = { 9.0, 9.0 };
    barry::getFrameExtent(nullptr, nullptr, nullptr, nullptr, extent);
    CHECK(extent[0] == 0.0 && extent[1] == 0.0);

    // finiteRod rejects empty and infinite rects.
    CHECK(barry::finiteRod(OfxRectD{ 0.0, 0.0, 10.0, 10.0 }));
    CHECK(!barry::finiteRod(OfxRectD{ 0.0, 0.0, 0.0, 10.0 }));
    CHECK(!barry::finiteRod(OfxRectD{ static_cast<double>(kOfxFlagInfiniteMin),
                                      static_cast<double>(kOfxFlagInfiniteMin),
                                      static_cast<double>(kOfxFlagInfiniteMax),
                                      static_cast<double>(kOfxFlagInfiniteMax) }));

    const OfxRectD united = barry::unionRod(OfxRectD{ 0.0, 0.0, 5.0, 5.0 },
                                            OfxRectD{ -2.0, 3.0, 8.0, 9.0 });
    CHECK(united.x1 == -2.0 && united.y1 == 0.0 && united.x2 == 8.0 && united.y2 == 9.0);
    CHECK(barry::unionRod(OfxRectD{ 0.0, 0.0, 1.0, 1.0 },
                          OfxRectD{ 0.0, 0.0, 0.0, 0.0 }).x2 == 1.0);
}

} // namespace

int main()
{
    testPixelFormat();
    testStatus();
    testLogger();
    testHostSuites();
    testProps();
    testParamDefsAndValues();
    testFrameGeometry();

    if (g_failures == 0) {
        std::printf("%d checks, 0 failures\nALL PASSED\n", g_checks);
        return 0;
    }
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return 1;
}
