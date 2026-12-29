// Render.cpp
// The pixel loop. Copy it, then change the per-pixel line in copyPixel().
//
// Rules this loop follows (each one is a real host behaviour):
//   - Use paramGetValueAtTime (through readFrameParams) for every render read.
//   - Walk the RENDER WINDOW, clipped to both images' bounds. Bounds are pixels.
//   - Step through rows with rowBytes, not width * bytesPerPixel: a host may pad rows.
//   - Outside the source image the output is transparent black.
#include "Render.h"
#include "FrameParams.h"
#include "PixelMath.h"
#include <algorithm>
#include <cstddef>
#include <cstring>

namespace {

// Bytes per RGBA pixel for a depth string, or 0 when the depth is not supported.
int bytesPerPixel(const char *depth)
{
    if (depth == nullptr)
        return 0;
    if (std::strcmp(depth, kOfxBitDepthFloat) == 0) return 16;   // 4 x float
    if (std::strcmp(depth, kOfxBitDepthShort) == 0) return 8;    // 4 x uint16
    if (std::strcmp(depth, kOfxBitDepthByte) == 0)  return 4;    // 4 x uint8
    return 0;
}

// One pixel: the effect's per-pixel line. `src` is null outside the source image.
void copyPixel(const void *src, void *dst, int bpp, float k)
{
    if (src == nullptr) {
        std::memset(dst, 0, static_cast<size_t>(bpp));
        return;
    }
    if (bpp == 16) {
        const float *s = static_cast<const float *>(src);
        float *d = static_cast<float *>(dst);
        for (int c = 0; c < 4; ++c) d[c] = pixelmath::scaleFloat(s[c], k);
    } else if (bpp == 8) {
        const std::uint16_t *s = static_cast<const std::uint16_t *>(src);
        std::uint16_t *d = static_cast<std::uint16_t *>(dst);
        for (int c = 0; c < 4; ++c) d[c] = pixelmath::scaleShort(s[c], k);
    } else {
        const std::uint8_t *s = static_cast<const std::uint8_t *>(src);
        std::uint8_t *d = static_cast<std::uint8_t *>(dst);
        for (int c = 0; c < 4; ++c) d[c] = pixelmath::scaleByte(s[c], k);
    }
}

} // namespace

OfxStatus render(OfxImageEffectHandle effect, OfxPropertySetHandle inArgs)
{
    // What to render: the time, and the window (x1, y1, x2, y2) in pixels.
    double time = 0.0;
    int win[4] = { 0, 0, 0, 0 };
    gPropHost->propGetDouble(inArgs, kOfxPropTime, 0, &time);
    for (int i = 0; i < 4; ++i)
        gPropHost->propGetInt(inArgs, kOfxImageEffectPropRenderWindow, i, &win[i]);

    // The two clips of this instance.
    OfxImageClipHandle srcClip = nullptr, dstClip = nullptr;
    gEffectHost->clipGetHandle(effect, kOfxImageEffectSimpleSourceClipName, &srcClip, nullptr);
    gEffectHost->clipGetHandle(effect, kOfxImageEffectOutputClipName, &dstClip, nullptr);
    if (srcClip == nullptr || dstClip == nullptr)
        return kOfxStatFailed;

    // All plain parameters, read once for this frame.
    OfxParamSetHandle paramSet = nullptr;
    gEffectHost->getParamSet(effect, &paramSet);
    const FrameParams fp = readFrameParams(paramSet, time);
    const float k = pixelmath::opacityFactor(fp.opacity);

    OfxPropertySetHandle srcImg = nullptr, dstImg = nullptr;
    const OfxStatus srcSt = gEffectHost->clipGetImage(srcClip, time, nullptr, &srcImg);
    const OfxStatus dstSt = gEffectHost->clipGetImage(dstClip, time, nullptr, &dstImg);
    OfxStatus result = kOfxStatFailed;

    if (srcSt == kOfxStatOK && dstSt == kOfxStatOK && srcImg && dstImg) {
        void *srcData = nullptr, *dstData = nullptr;
        gPropHost->propGetPointer(srcImg, kOfxImagePropData, 0, &srcData);
        gPropHost->propGetPointer(dstImg, kOfxImagePropData, 0, &dstData);

        int srcB[4] = { 0, 0, 0, 0 }, dstB[4] = { 0, 0, 0, 0 };
        for (int i = 0; i < 4; ++i) {
            gPropHost->propGetInt(srcImg, kOfxImagePropBounds, i, &srcB[i]);
            gPropHost->propGetInt(dstImg, kOfxImagePropBounds, i, &dstB[i]);
        }
        int srcRow = 0, dstRow = 0;
        gPropHost->propGetInt(srcImg, kOfxImagePropRowBytes, 0, &srcRow);
        gPropHost->propGetInt(dstImg, kOfxImagePropRowBytes, 0, &dstRow);

        char *srcDepth = nullptr, *dstDepth = nullptr;
        gPropHost->propGetString(srcImg, kOfxImageEffectPropPixelDepth, 0, &srcDepth);
        gPropHost->propGetString(dstImg, kOfxImageEffectPropPixelDepth, 0, &dstDepth);

        const int bpp = bytesPerPixel(dstDepth);
        // Source and output share one depth (SupportsMultipleClipDepths is 0).
        if (dstData && dstRow != 0 && bpp != 0 && srcDepth != nullptr && dstDepth != nullptr &&
            std::strcmp(srcDepth, dstDepth) == 0) {
            // The area to write: the render window, clipped to the output image.
            const int x1 = std::max(win[0], dstB[0]), y1 = std::max(win[1], dstB[1]);
            const int x2 = std::min(win[2], dstB[2]), y2 = std::min(win[3], dstB[3]);
            for (int y = y1; y < y2; ++y) {
                char *dstRowPtr = static_cast<char *>(dstData)
                                + static_cast<std::ptrdiff_t>(y - dstB[1]) * dstRow;
                const char *srcRowPtr = nullptr;
                if (srcData != nullptr && srcRow != 0 && y >= srcB[1] && y < srcB[3])
                    srcRowPtr = static_cast<const char *>(srcData)
                              + static_cast<std::ptrdiff_t>(y - srcB[1]) * srcRow;
                for (int x = x1; x < x2; ++x) {
                    const bool inside = srcRowPtr != nullptr && x >= srcB[0] && x < srcB[2];
                    const void *s = inside
                        ? static_cast<const void *>(srcRowPtr + static_cast<std::ptrdiff_t>(x - srcB[0]) * bpp)
                        : nullptr;
                    void *d = dstRowPtr + static_cast<std::ptrdiff_t>(x - dstB[0]) * bpp;
                    copyPixel(s, d, bpp, k);
                }
            }
            result = kOfxStatOK;
        }
    }

    if (srcSt == kOfxStatOK && srcImg) gEffectHost->clipReleaseImage(srcImg);
    if (dstSt == kOfxStatOK && dstImg) gEffectHost->clipReleaseImage(dstImg);
    return result;
}
