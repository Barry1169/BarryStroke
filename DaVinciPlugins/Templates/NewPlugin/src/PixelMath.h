// PixelMath.h
// The per-pixel maths of the effect. No OpenFX types in here, so it can be
// unit tested on its own, and it is the first place to put new maths.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace pixelmath {

// A percentage (0..100) as a factor (0..1). Out-of-range values are clamped.
inline float opacityFactor(double percent) noexcept
{
    const double f = percent / 100.0;
    return static_cast<float>(std::min(1.0, std::max(0.0, f)));
}

inline float scaleFloat(float v, float k) noexcept
{
    return v * k;
}

inline std::uint16_t scaleShort(std::uint16_t v, float k) noexcept
{
    const float r = std::round(static_cast<float>(v) * k);
    return static_cast<std::uint16_t>(std::min(65535.0f, std::max(0.0f, r)));
}

inline std::uint8_t scaleByte(std::uint8_t v, float k) noexcept
{
    const float r = std::round(static_cast<float>(v) * k);
    return static_cast<std::uint8_t>(std::min(255.0f, std::max(0.0f, r)));
}

} // namespace pixelmath
