// PixelFormat.h
// ---------------------------------------------------------------------------
// Shared / PixelFormat.h — pixel format vocabulary, with NO OpenFX dependency.
//
// WHY THIS IS SHARED
//   Both Barry plugins contain the same three lines in Render.cpp:
//
//       if   (depth == kOfxBitDepthFloat) bpp = 16;
//       else if (depth == kOfxBitDepthShort) bpp = 8;
//       else if (depth == kOfxBitDepthByte)  bpp = 4;
//
//   ObjectRemoverPlugin instead maps the OFX strings to its own host-agnostic
//   enums (core/Types.h) and refuses to let core/ include an OFX header.
//   That boundary is worth keeping, so this header does the same: enums and
//   byte arithmetic only, and it is safe to include from host-agnostic code.
//
// USAGE
//   #include "barry/PixelFormat.h"
//   int bytes = barry::pixelBytes(barry::BitDepth::Float, barry::ComponentSet::RGBA);  // 16
//   if (barry::nameToDepth("OfxBitDepthFloat") == barry::BitDepth::Float) { ... }
//
// RULES FOR THIS HEADER
//   - Do NOT include ofx*.h here.  The whole point is that core/pipeline code
//     can use it without pulling in the host API.
//   - The OFX string <-> enum mapping belongs in the plugin's OFX adapter
//     layer, not here.  nameToDepth() is provided for convenience but prefer
//     doing the mapping once, next to the OFX call that produced the string.
// ---------------------------------------------------------------------------
#pragma once

#include <cstdint>

namespace barry {

/// Mirrors the OFX bit depths (ofxCore.h: kOfxBitDepthNone/Byte/Short/Half/Float).
enum class BitDepth : std::uint8_t {
    None = 0,
    Byte,    ///< unsigned 8-bit integer, normalised 0..1
    Short,   ///< unsigned 16-bit INTEGER, not a float
    Half,    ///< IEEE-754 binary16
    Float    ///< IEEE-754 binary32
};

/// Mirrors the OFX component sets (ofxImageEffect.h).
enum class ComponentSet : std::uint8_t {
    None = 0,
    RGBA,
    RGB,
    Alpha
};

/// Bytes per component, 0 for None.
inline int bitDepthComponentBytes(BitDepth d) noexcept
{
    switch (d) {
    case BitDepth::Byte:  return 1;
    case BitDepth::Short: return 2;
    case BitDepth::Half:  return 2;
    case BitDepth::Float: return 4;
    case BitDepth::None:  break;
    }
    return 0;
}

/// Components per pixel: RGBA=4, RGB=3, Alpha=1, None=0.
inline int componentCount(ComponentSet c) noexcept
{
    switch (c) {
    case ComponentSet::RGBA:  return 4;
    case ComponentSet::RGB:   return 3;
    case ComponentSet::Alpha: return 1;
    case ComponentSet::None:  break;
    }
    return 0;
}

/// Bytes per pixel across every component, 0 when either part is None.
inline int pixelBytes(BitDepth depth, ComponentSet components) noexcept
{
    const int comps = componentCount(components);
    const int bytes = bitDepthComponentBytes(depth);
    return (comps > 0 && bytes > 0) ? comps * bytes : 0;
}

/// True when a format can actually be addressed pixel by pixel.
inline bool usable(BitDepth depth, ComponentSet components) noexcept
{
    return pixelBytes(depth, components) > 0;
}

/// Human-readable name, e.g. for a log line.
inline const char *bitDepthName(BitDepth d) noexcept
{
    switch (d) {
    case BitDepth::Byte:  return "Byte";
    case BitDepth::Short: return "Short";
    case BitDepth::Half:  return "Half";
    case BitDepth::Float: return "Float";
    case BitDepth::None:  break;
    }
    return "None";
}

inline const char *componentSetName(ComponentSet c) noexcept
{
    switch (c) {
    case ComponentSet::RGBA:  return "RGBA";
    case ComponentSet::RGB:   return "RGB";
    case ComponentSet::Alpha: return "Alpha";
    case ComponentSet::None:  break;
    }
    return "None";
}

/// OFX's own spelling of a depth (kOfxBitDepthFloat, ...).
inline const char *bitDepthOfxName(BitDepth d) noexcept
{
    switch (d) {
    case BitDepth::Byte:  return "OfxBitDepthByte";
    case BitDepth::Short: return "OfxBitDepthShort";
    case BitDepth::Half:  return "OfxBitDepthHalf";
    case BitDepth::Float: return "OfxBitDepthFloat";
    case BitDepth::None:  break;
    }
    return "OfxBitDepthNone";
}

} // namespace barry
