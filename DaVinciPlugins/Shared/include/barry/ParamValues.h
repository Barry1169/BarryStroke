// ParamValues.h
// ---------------------------------------------------------------------------
// Shared / ParamValues.h — typed parameter access, bound to one set and time.
//
// WHY THIS IS SHARED
//   Every plugin reads parameters in three places (render, overlay, inspector
//   visibility) and each hand-rolls the same getDouble/getInt/getRGB.  Two
//   rules must live in exactly one place:
//     - Reads use paramGetValueAtTime, never paramGetValue, so keyframed
//       values are honoured everywhere.  (ofxParam.h: paramGetValue "should
//       only be called from within a kOfxActionInstanceChanged or interact
//       action and never from the render actions".  Getting this wrong looks
//       like a plugin that randomly ignores animation.)
//     - A missing parameter must leave the caller's value alone rather than
//       inventing one, so a partially-described host degrades instead of
//       producing garbage.
//
// USAGE
//   #include "barry/ParamValues.h"
//
//   const barry::ParamValues pv(gSuites.params, gSuites.props, paramSet, time);
//   double w = pv.realOr("strokeWidth", 1.0);      // 1.0 when absent
//   int on = pv.intOr("strokeOn", 0);
//   double rgb[3];
//   if (pv.rgb("strokeColor", rgb)) { ... }
//   pv.setReal("statusText", "rendered");           // writes at `time`
//
// RULES FOR THIS HEADER
//   - Header-only.
//   - Every method is noexcept and returns false (or the caller's fallback)
//     when the parameter is missing or unreadable.  It never writes to a
//     caller's out-parameter on failure.
// ---------------------------------------------------------------------------
#pragma once

#include <string>

#include "ofxCore.h"
#include "ofxParam.h"

#include "barry/Logger.h"
#include "barry/Props.h"
#include "barry/Status.h"

namespace barry {

class ParamValues {
public:
    ParamValues() = default;
    ParamValues(const OfxParameterSuiteV1 *suite, const OfxPropertySuiteV1 *propSuite,
                OfxParamSetHandle paramSet, double time) noexcept
        : suite_(suite), propSuite_(propSuite), paramSet_(paramSet), time_(time) {}

    bool valid() const noexcept { return suite_ != nullptr && paramSet_ != nullptr; }
    double time() const noexcept { return time_; }
    OfxParamSetHandle paramSet() const noexcept { return paramSet_; }

    OfxParamHandle handle(const char *name) const noexcept
    {
        if (!valid() || name == nullptr) {
            return nullptr;
        }
        OfxParamHandle h = nullptr;
        if (suite_->paramGetHandle(paramSet_, name, &h, nullptr) != kOfxStatOK) {
            return nullptr;
        }
        return h;
    }

    /// The parameter's property set, for the properties the value helpers do
    /// not cover.  Invalid Props when the parameter is absent.
    Props props(const char *name) const noexcept
    {
        OfxParamHandle h = handle(name);
        if (h == nullptr) {
            return Props();
        }
        OfxPropertySetHandle p = nullptr;
        if (suite_->paramGetPropertySet(h, &p) != kOfxStatOK || p == nullptr) {
            return Props();
        }
        return Props(propSuite_, p);
    }

    // --- reads -------------------------------------------------------------
    bool getInt(const char *name, int &out) const noexcept
    {
        OfxParamHandle h = handle(name);
        if (h == nullptr) {
            return false;
        }
        return suite_->paramGetValueAtTime(h, time_, &out) == kOfxStatOK;
    }

    bool getDouble(const char *name, double &out) const noexcept
    {
        OfxParamHandle h = handle(name);
        if (h == nullptr) {
            return false;
        }
        return suite_->paramGetValueAtTime(h, time_, &out) == kOfxStatOK;
    }

    /// A Boolean parameter is an integer 0/1.
    bool getBool(const char *name, bool &out) const noexcept
    {
        int v = 0;
        if (!getInt(name, v)) {
            return false;
        }
        out = (v != 0);
        return true;
    }

    bool getRGB(const char *name, double out[3]) const noexcept
    {
        OfxParamHandle h = handle(name);
        if (h == nullptr || out == nullptr) {
            return false;
        }
        return suite_->paramGetValueAtTime(h, time_, &out[0], &out[1], &out[2]) == kOfxStatOK;
    }

    /// The parameter's OFX type string (kOfxParamTypeDouble, ...), or empty
    /// when the parameter is absent or the host will not say.
    ///
    /// Check this before getString().  paramGetValueAtTime is variadic with no
    /// type tag: the host reads it according to the parameter's own type, so
    /// asking a Boolean or Double parameter for a `char**` makes the host write
    /// an int or double into a pointer-sized slot.  That is undefined behaviour
    /// and has crashed plugins.  The other accessors are unambiguous enough in
    /// practice, but a caller that is unsure should check here first.
    std::string type(const char *name) const noexcept
    {
        Props p = props(name);
        if (!p.valid()) {
            return {};
        }
        return p.getString(kOfxParamPropType, 0);
    }

    bool isString(const char *name) const noexcept
    {
        const std::string t = type(name);
        return t == kOfxParamTypeString || t == kOfxParamTypeStrChoice;
    }

    /// Read a String or StrChoice parameter.  For any other type, returns false
    /// without calling the host, because the call would be undefined behaviour.
    bool getString(const char *name, std::string &out) const noexcept
    {
        if (!isString(name)) {
            return false;
        }
        OfxParamHandle h = handle(name);
        if (h == nullptr) {
            return false;
        }
        char *v = nullptr;
        if (suite_->paramGetValueAtTime(h, time_, &v) != kOfxStatOK || v == nullptr) {
            return false;
        }
        out = v;
        return true;
    }

    // --- reads with a fallback --------------------------------------------
    int intOr(const char *name, int def) const noexcept
    {
        int v = def;
        getInt(name, v);
        return v;
    }

    double realOr(const char *name, double def) const noexcept
    {
        double v = def;
        getDouble(name, v);
        return v;
    }

    bool boolOr(const char *name, bool def) const noexcept
    {
        bool v = def;
        getBool(name, v);
        return v;
    }

    // --- writes ------------------------------------------------------------
    /// Writes at the bound time.  Several writes should be wrapped in one
    /// paramEditBegin/paramEditEnd group by the caller.
    bool setInt(const char *name, int value) const noexcept
    {
        OfxParamHandle h = handle(name);
        if (h == nullptr) {
            return false;
        }
        return suite_->paramSetValueAtTime(h, time_, value) == kOfxStatOK;
    }

    bool setDouble(const char *name, double value) const noexcept
    {
        OfxParamHandle h = handle(name);
        if (h == nullptr) {
            return false;
        }
        return suite_->paramSetValueAtTime(h, time_, value) == kOfxStatOK;
    }

    bool setBool(const char *name, bool value) const noexcept
    {
        return setInt(name, value ? 1 : 0);
    }

    /// Write a String or StrChoice parameter.  Refuses other types for the same
    /// reason getString() does.
    bool setString(const char *name, const char *value) const noexcept
    {
        if (!isString(name)) {
            return false;
        }
        OfxParamHandle h = handle(name);
        if (h == nullptr) {
            return false;
        }
        return suite_->paramSetValueAtTime(h, time_, value ? value : "") == kOfxStatOK;
    }

    /// True when the parameter has at least one keyframe.  Useful for the
    /// "key when already keyed, otherwise one constant" rule.
    bool hasKeys(const char *name) const noexcept
    {
        OfxParamHandle h = handle(name);
        if (h == nullptr) {
            return false;
        }
        unsigned int n = 0;
        if (suite_->paramGetNumKeys(h, &n) != kOfxStatOK) {
            return false;
        }
        return n > 0u;
    }

private:
    const OfxParameterSuiteV1 *suite_ = nullptr;
    const OfxPropertySuiteV1 *propSuite_ = nullptr;
    OfxParamSetHandle paramSet_ = nullptr;
    double time_ = 0.0;
};

} // namespace barry
