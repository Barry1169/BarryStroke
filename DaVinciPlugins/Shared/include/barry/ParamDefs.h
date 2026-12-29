// ParamDefs.h
// ---------------------------------------------------------------------------
// Shared / ParamDefs.h — one line per Inspector control.
//
// WHY THIS IS SHARED
//   Defining a parameter is ten propSet calls of boilerplate.  All three
//   plugins have their own copy of the same helpers:
//     - BarryShape/BarryStroke: anonymous-namespace defineBool/defineDouble/...
//     - ObjectRemoverPlugin:    a Definer class plus a ParamDefs table
//   This is those helpers as one small class, with the parameter names passed
//   in — never hardcoded.
//
// USAGE
//   #include "barry/ParamDefs.h"
//
//   barry::ParamDefs d(gSuites.params, gSuites.props, ps);
//   d.boolBox   ("fillOn",   "Fill",        1);
//   d.group     ("fillGroup", "Fill",       1);
//   d.choice    ("fillType", "Fill type",   {"None", "Solid", "Gradient"}, 1, "fillGroup");
//   d.rgb       ("fillColor", "Fill color", 0.0, 1.0, 0.0, "fillGroup");
//   d.real      ("opacity",  "Opacity (%)", 100.0, 0.0, 100.0, 0.0, 100.0, "fillGroup");
//
//   // Anything unusual: define it raw, then set the extra properties yourself.
//   barry::Props p = d.raw(kOfxParamTypeDouble2D, "pt0", "Point 0", "points", false);
//   p.setString(kOfxParamPropDoubleType, 0, kOfxParamDoubleTypePlain);
//
// RULES FOR THIS HEADER
//   - Header-only.
//   - Call order IS Inspector order.  Define a group before its children.
//   - `secret` = start hidden.  Anything a visibility rule can hide must start
//     hidden, or Reset leaves it showing.
//   - The script name you pass is saved-project ABI.  Never rename one.
// ---------------------------------------------------------------------------
#pragma once

#include <initializer_list>
#include <string>

#include "ofxCore.h"
#include "ofxParam.h"
#include "ofxProperty.h"

#include "barry/Logger.h"
#include "barry/Props.h"
#include "barry/Status.h"

namespace barry {

class ParamDefs {
public:
    ParamDefs() = default;
    ParamDefs(const OfxParameterSuiteV1 *paramSuite, const OfxPropertySuiteV1 *propSuite,
              OfxParamSetHandle paramSet) noexcept
        : params_(paramSuite), props_(propSuite), paramSet_(paramSet) {}

    bool valid() const noexcept { return params_ != nullptr && props_ != nullptr && paramSet_ != nullptr; }

    /// How many parameters were defined.  Handy in a log line.
    int count() const noexcept { return count_; }

    /// Define a parameter and return its PROPERTY SET (not a parameter handle —
    /// paramDefine's out-parameter is a property set).  Null on failure.
    OfxPropertySetHandle define(const char *type, const char *name) noexcept
    {
        if (!valid() || type == nullptr || name == nullptr) {
            return nullptr;
        }
        OfxPropertySetHandle props = nullptr;
        const OfxStatus st = params_->paramDefine(paramSet_, type, name, &props);
        if (st != kOfxStatOK || props == nullptr) {
            barryLogError("paramDefine('%s', '%s') -> %s", type, name, statusName(st));
            return nullptr;
        }
        ++count_;
        return props;
    }

    Props raw(const char *type, const char *name, const char *label = nullptr,
              const char *parent = nullptr, bool secret = false) noexcept
    {
        OfxPropertySetHandle handle = define(type, name);
        if (handle == nullptr) {
            return Props();
        }
        Props p(props_, handle);
        if (label != nullptr) {
            p.setString(kOfxPropLabel, 0, label);
        }
        if (parent != nullptr) {
            p.setString(kOfxParamPropParent, 0, parent);
        }
        if (secret) {
            p.setInt(kOfxParamPropSecret, 0, 1);
        }
        return p;
    }

    // --- the common types --------------------------------------------------
    /// Checkbox.  Stored as an integer 0/1.
    Props boolBox(const char *name, const char *label, int def,
                  const char *parent = nullptr, bool secret = false) noexcept
    {
        Props p = raw(kOfxParamTypeBoolean, name, label, parent, secret);
        p.setInt(kOfxParamPropDefault, 0, def);
        return p;
    }

    Props integer(const char *name, const char *label, int def, int mn, int mx,
                  int dmn, int dmx, const char *parent = nullptr, bool secret = false) noexcept
    {
        Props p = raw(kOfxParamTypeInteger, name, label, parent, secret);
        p.setInt(kOfxParamPropDefault, 0, def);
        p.setInt(kOfxParamPropMin, 0, mn);
        p.setInt(kOfxParamPropMax, 0, mx);
        p.setInt(kOfxParamPropDisplayMin, 0, dmn);
        p.setInt(kOfxParamPropDisplayMax, 0, dmx);
        return p;
    }

    Props real(const char *name, const char *label, double def, double mn, double mx,
               double dmn, double dmx, const char *parent = nullptr,
               bool secret = false) noexcept
    {
        Props p = raw(kOfxParamTypeDouble, name, label, parent, secret);
        p.setDouble(kOfxParamPropDefault, 0, def);
        p.setDouble(kOfxParamPropMin, 0, mn);
        p.setDouble(kOfxParamPropMax, 0, mx);
        p.setDouble(kOfxParamPropDisplayMin, 0, dmn);
        p.setDouble(kOfxParamPropDisplayMax, 0, dmx);
        return p;
    }

    Props choice(const char *name, const char *label, std::initializer_list<const char *> options,
                 int def, const char *parent = nullptr, bool secret = false) noexcept
    {
        Props p = raw(kOfxParamTypeChoice, name, label, parent, secret);
        int i = 0;
        for (const char *o : options) {
            p.setString(kOfxParamPropChoiceOption, i++, o);
        }
        p.setInt(kOfxParamPropDefault, 0, def);
        return p;
    }

    /// String-valued choice.  Prefer this over Choice when the option list can
    /// change between releases: an index Choice stores a number in the project,
    /// so every index shifts when an option is inserted or removed.
    Props strChoice(const char *name, const char *label, std::initializer_list<const char *> options,
                    int def, const char *parent = nullptr, bool secret = false) noexcept
    {
        Props p = raw(kOfxParamTypeStrChoice, name, label, parent, secret);
        int i = 0;
        for (const char *o : options) {
            p.setString(kOfxParamPropChoiceOption, i++, o);
        }
        p.setInt(kOfxParamPropDefault, 0, def);
        return p;
    }

    /// RGB colour.  Sets the three defaults only.
    ///
    /// Deliberately no Min/Max/DisplayMin/DisplayMax: BarryStroke defines an
    /// RGB parameter with defaults alone, and adding a range changes what the
    /// host's colour picker accepts.  A plugin that wants the 0..1 range can
    /// set it on the returned Props:
    ///
    ///     Props c = d.rgb("fillColor", "Fill", 0, 1, 0);
    ///     for (int i = 0; i < 3; ++i) { c.setDouble(kOfxParamPropMin, i, 0.0);
    ///                                   c.setDouble(kOfxParamPropMax, i, 1.0); }
    Props rgb(const char *name, const char *label, double r, double g, double b,
              const char *parent = nullptr, bool secret = false) noexcept
    {
        Props p = raw(kOfxParamTypeRGB, name, label, parent, secret);
        const double def[3] = { r, g, b };
        for (int d = 0; d < 3; ++d) {
            p.setDouble(kOfxParamPropDefault, d, def[d]);
        }
        return p;
    }

    Props group(const char *name, const char *label, int open,
                bool secret = false) noexcept
    {
        Props p = raw(kOfxParamTypeGroup, name, label, nullptr, secret);
        p.setInt(kOfxParamPropGroupOpen, 0, open);
        return p;
    }

    Props button(const char *name, const char *label, const char *parent = nullptr,
                 bool secret = false) noexcept
    {
        return raw(kOfxParamTypePushButton, name, label, parent, secret);
    }

    Props page(const char *name, const char *label) noexcept
    {
        return raw(kOfxParamTypePage, name, label, nullptr, false);
    }

    Props text(const char *name, const char *label, const char *def, bool secret = false) noexcept
    {
        Props p = raw(kOfxParamTypeString, name, label, nullptr, secret);
        p.setString(kOfxParamPropStringMode, 0, kOfxParamStringIsSingleLine);
        p.setString(kOfxParamPropDefault, 0, def ? def : "");
        p.setInt(kOfxParamPropPersistant, 0, 1);
        return p;
    }

private:
    const OfxParameterSuiteV1 *params_ = nullptr;
    const OfxPropertySuiteV1 *props_ = nullptr;
    OfxParamSetHandle paramSet_ = nullptr;
    int count_ = 0;
};

// ---------------------------------------------------------------------------
// Inspector state that is not a definition: show/hide and folder open/close.
// Both Barry plugins carry identical copies of these two functions.
// ---------------------------------------------------------------------------

/// Show or hide one parameter at runtime (the Secret property).
/// Returns false when the parameter does not exist.
inline bool setParamHidden(const OfxParameterSuiteV1 *params, const OfxPropertySuiteV1 *props,
                           OfxParamSetHandle paramSet, const char *name, bool hidden) noexcept
{
    if (params == nullptr || props == nullptr || paramSet == nullptr || name == nullptr) {
        return false;
    }
    OfxParamHandle h = nullptr;
    if (params->paramGetHandle(paramSet, name, &h, nullptr) != kOfxStatOK || h == nullptr) {
        return false;
    }
    OfxPropertySetHandle p = nullptr;
    if (params->paramGetPropertySet(h, &p) != kOfxStatOK || p == nullptr) {
        return false;
    }
    Props(props, p).setInt(kOfxParamPropSecret, 0, hidden ? 1 : 0);
    return true;
}

/// Open or close a group folder while the plugin runs.
inline bool setGroupOpen(const OfxParameterSuiteV1 *params, const OfxPropertySuiteV1 *props,
                         OfxParamSetHandle paramSet, const char *name, bool open) noexcept
{
    if (params == nullptr || props == nullptr || paramSet == nullptr || name == nullptr) {
        return false;
    }
    OfxParamHandle h = nullptr;
    if (params->paramGetHandle(paramSet, name, &h, nullptr) != kOfxStatOK || h == nullptr) {
        return false;
    }
    OfxPropertySetHandle p = nullptr;
    if (params->paramGetPropertySet(h, &p) != kOfxStatOK || p == nullptr) {
        return false;
    }
    Props(props, p).setInt(kOfxParamPropGroupOpen, 0, open ? 1 : 0);
    return true;
}

} // namespace barry
