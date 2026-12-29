// Props.h
// ---------------------------------------------------------------------------
// Shared / Props.h — a property set that cannot fail.
//
// WHY THIS IS SHARED
//   Hosts differ in which optional properties they populate.  A plugin that
//   treats a missing optional property as fatal will not load in more than one
//   host.  This wrapper takes a caller-supplied default on every get and logs
//   (never throws, never aborts) on every failed set.
//
//   Taken from ObjectRemoverPlugin's Props class, which was the most defensive
//   of the three implementations.
//
// USAGE
//   #include "barry/Props.h"
//
//   barry::Props p(gSuites.props, handle);
//   p.setString(kOfxPropLabel, 0, "My Plugin");
//   int n = p.getInt(kOfxPropDimensions, 0, 1);   // 1 when absent
//   std::string s = p.getString(kOfxPropName, 0);
//
// RULES FOR THIS HEADER
//   - Header-only.
//   - Every method is noexcept and null-safe; a default-constructed Props is
//     simply inert.
//   - Failures are logged at Verbose, not Error: a missing optional property is
//     normal host behaviour, not a problem the user can act on.
// ---------------------------------------------------------------------------
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "ofxCore.h"
#include "ofxProperty.h"

#include "barry/Logger.h"
#include "barry/Status.h"

namespace barry {

class Props {
public:
    Props() = default;
    Props(const OfxPropertySuiteV1 *suite, OfxPropertySetHandle handle) noexcept
        : suite_(suite), handle_(handle) {}

    bool valid() const noexcept { return suite_ != nullptr && handle_ != nullptr; }
    OfxPropertySetHandle handle() const noexcept { return handle_; }
    const OfxPropertySuiteV1 *suite() const noexcept { return suite_; }

    // --- writes ------------------------------------------------------------
    void setString(const char *prop, int index, const char *value) const noexcept
    {
        if (!valid() || prop == nullptr) {
            return;
        }
        const OfxStatus st = suite_->propSetString(handle_, prop, index, value ? value : "");
        if (st != kOfxStatOK) {
            barryLogVerbose("propSetString('%s', %d) -> %s", prop, index, statusName(st));
        }
    }

    /// Indexed writes, falling back one by one when the host rejects the N-form
    /// on a property whose dimension is fixed.
    void setStringN(const char *prop, const std::vector<const char *> &values) const noexcept
    {
        if (!valid() || prop == nullptr || values.empty()) {
            return;
        }
        OfxStatus st = suite_->propSetStringN(handle_, prop, static_cast<int>(values.size()),
                                              values.data());
        if (st != kOfxStatOK) {
            for (std::size_t i = 0; i < values.size(); ++i) {
                st = suite_->propSetString(handle_, prop, static_cast<int>(i),
                                           values[i] ? values[i] : "");
                if (st != kOfxStatOK) {
                    barryLogVerbose("propSetString('%s', %d) fallback -> %s", prop,
                                    static_cast<int>(i), statusName(st));
                    break;
                }
            }
        }
    }

    void setInt(const char *prop, int index, int value) const noexcept
    {
        if (!valid() || prop == nullptr) {
            return;
        }
        const OfxStatus st = suite_->propSetInt(handle_, prop, index, value);
        if (st != kOfxStatOK) {
            barryLogVerbose("propSetInt('%s', %d) -> %s", prop, index, statusName(st));
        }
    }

    void setDouble(const char *prop, int index, double value) const noexcept
    {
        if (!valid() || prop == nullptr) {
            return;
        }
        const OfxStatus st = suite_->propSetDouble(handle_, prop, index, value);
        if (st != kOfxStatOK) {
            barryLogVerbose("propSetDouble('%s', %d) -> %s", prop, index, statusName(st));
        }
    }

    /// Two doubles, preferring the N-form and falling back to indexed writes.
    void setDouble2(const char *prop, double x, double y) const noexcept
    {
        if (!valid() || prop == nullptr) {
            return;
        }
        const double v[2] = { x, y };
        OfxStatus st = suite_->propSetDoubleN(handle_, prop, 2, v);
        if (st != kOfxStatOK) {
            st = suite_->propSetDouble(handle_, prop, 0, x);
            if (st == kOfxStatOK) {
                st = suite_->propSetDouble(handle_, prop, 1, y);
            }
            if (st != kOfxStatOK) {
                barryLogVerbose("propSetDouble2('%s') -> %s", prop, statusName(st));
            }
        }
    }

    void setPointer(const char *prop, int index, void *value) const noexcept
    {
        if (!valid() || prop == nullptr) {
            return;
        }
        const OfxStatus st = suite_->propSetPointer(handle_, prop, index, value);
        if (st != kOfxStatOK) {
            barryLogVerbose("propSetPointer('%s', %d) -> %s", prop, index, statusName(st));
        }
    }

    void reset(const char *prop) const noexcept
    {
        if (!valid() || prop == nullptr) {
            return;
        }
        const OfxStatus st = suite_->propReset(handle_, prop);
        if (st != kOfxStatOK) {
            barryLogVerbose("propReset('%s') -> %s", prop, statusName(st));
        }
    }

    // --- reads -------------------------------------------------------------
    int getInt(const char *prop, int index, int fallback) const noexcept
    {
        if (!valid() || prop == nullptr) {
            return fallback;
        }
        int v = fallback;
        if (suite_->propGetInt(handle_, prop, index, &v) != kOfxStatOK) {
            return fallback;
        }
        return v;
    }

    double getDouble(const char *prop, int index, double fallback) const noexcept
    {
        if (!valid() || prop == nullptr) {
            return fallback;
        }
        double v = fallback;
        if (suite_->propGetDouble(handle_, prop, index, &v) != kOfxStatOK) {
            return fallback;
        }
        return v;
    }

    std::string getString(const char *prop, int index) const noexcept
    {
        if (!valid() || prop == nullptr) {
            return {};
        }
        char *v = nullptr;
        if (suite_->propGetString(handle_, prop, index, &v) != kOfxStatOK || v == nullptr) {
            return {};
        }
        return std::string(v);
    }

    void *getPointer(const char *prop, int index) const noexcept
    {
        if (!valid() || prop == nullptr) {
            return nullptr;
        }
        void *v = nullptr;
        if (suite_->propGetPointer(handle_, prop, index, &v) != kOfxStatOK) {
            return nullptr;
        }
        return v;
    }

    int dimension(const char *prop) const noexcept
    {
        if (!valid() || prop == nullptr) {
            return 0;
        }
        int n = 0;
        if (suite_->propGetDimension(handle_, prop, &n) != kOfxStatOK) {
            return 0;
        }
        return n;
    }

    std::vector<std::string> getStringList(const char *prop) const noexcept
    {
        std::vector<std::string> out;
        const int n = dimension(prop);
        out.reserve(static_cast<std::size_t>(n > 0 ? n : 0));
        for (int i = 0; i < n; ++i) {
            out.push_back(getString(prop, i));
        }
        return out;
    }

    OfxRectI getRectI(const char *prop) const noexcept
    {
        OfxRectI r{ 0, 0, 0, 0 };
        if (!valid() || prop == nullptr) {
            return r;
        }
        if (suite_->propGetIntN(handle_, prop, 4, &r.x1) != kOfxStatOK) {
            return OfxRectI{ 0, 0, 0, 0 };
        }
        return r;
    }

    OfxPointD getPointD(const char *prop) const noexcept
    {
        OfxPointD p{ 1.0, 1.0 };
        if (!valid() || prop == nullptr) {
            return p;
        }
        if (suite_->propGetDoubleN(handle_, prop, 2, &p.x) != kOfxStatOK) {
            return OfxPointD{ 1.0, 1.0 };
        }
        return p;
    }

private:
    const OfxPropertySuiteV1 *suite_ = nullptr;
    OfxPropertySetHandle handle_ = nullptr;
};

} // namespace barry
