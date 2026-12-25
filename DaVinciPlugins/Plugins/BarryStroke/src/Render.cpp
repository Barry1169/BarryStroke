// Render.cpp
#include "Render.h"
#include "FrameParams.h"
#include "AlphaDist.h"
#include "Stroke.h"
#include "Regions.h"
#include <cstdio>
#include <cstring>
#include <cstddef>
#include <cmath>
#include <algorithm>
#include <vector>

OfxStatus render(OfxImageEffectHandle effect, OfxPropertySetHandle inArgs)
{
    // What to render: the time, and the window (x1, y1, x2, y2) in pixels.
    double time = 0.0;
    int win[4] = { 0, 0, 0, 0 };
    gPropHost->propGetDouble(inArgs, kOfxPropTime, 0, &time);
    for (int i = 0; i < 4; ++i)
        gPropHost->propGetInt(inArgs, kOfxImageEffectPropRenderWindow, i, &win[i]);

    // Proxy scale: pixels per canonical unit (1.0 = full size).
    double rscale[2] = { 1.0, 1.0 };
    barrystroke::getRenderScale(inArgs, rscale);

    // This instance's two clips.
    OfxImageClipHandle srcClip = nullptr, dstClip = nullptr;
    gEffectHost->clipGetHandle(effect, kOfxImageEffectSimpleSourceClipName, &srcClip, nullptr);
    gEffectHost->clipGetHandle(effect, kOfxImageEffectOutputClipName, &dstClip, nullptr);

    // All plain parameters, read once for this frame.
    OfxParamSetHandle paramSet = nullptr;
    gEffectHost->getParamSet(effect, &paramSet);
    const FrameParams fp = readFrameParams(paramSet, time);

    // The source RoD is the frame reference. The addressable image bounds can
    // be smaller after a Transform or a cropped fetch, and are not a substitute
    // for the actual video/image border.
    OfxRectD srcRod = { 0.0, 0.0, 0.0, 0.0 };
    const bool haveSrcRod = barrystroke::getSourceRod(effect, time, srcRod);
    double ext[2] = { 0.0, 0.0 };
    barrystroke::getFrameExtent(effect, haveSrcRod ? &srcRod : nullptr, ext);

    OfxRectD dstRod = { 0.0, 0.0, 0.0, 0.0 };
    OfxStatus dstRodSt = kOfxStatFailed;
    if (dstClip && gEffectHost->clipGetRegionOfDefinition)
        dstRodSt = gEffectHost->clipGetRegionOfDefinition(dstClip, time, &dstRod);

    char dbg[1024];
    std::snprintf(dbg, sizeof(dbg),
                  "Render begin pos=%d width=%.6g scale=%.6g,%.6g win=%d,%d,%d,%d "
                  "srcRod=%.6g,%.6g,%.6g,%.6g dstRod=%.6g,%.6g,%.6g,%.6g dstRodStatus=%d "
                  "extent=%.6g,%.6g",
                  fp.strokePos, fp.strokeW, rscale[0], rscale[1],
                  win[0], win[1], win[2], win[3],
                  srcRod.x1, srcRod.y1, srcRod.x2, srcRod.y2,
                  dstRod.x1, dstRod.y1, dstRod.x2, dstRod.y2, (int) dstRodSt,
                  ext[0], ext[1]);
    logLine(dbg);

    // Fetch the complete source RoD. A null output region is intentional:
    // with tiles disabled the host supplies its full output RoD, including
    // the expansion reported by getRegionOfDefinition and any Transform canvas.
    OfxPropertySetHandle srcImg = nullptr, dstImg = nullptr;
    OfxStatus srcSt = haveSrcRod
        ? gEffectHost->clipGetImage(srcClip, time, &srcRod, &srcImg)
        : gEffectHost->clipGetImage(srcClip, time, nullptr, &srcImg);
    OfxStatus dstSt = gEffectHost->clipGetImage(dstClip, time, nullptr, &dstImg);
    OfxStatus result = kOfxStatFailed;
    std::snprintf(dbg, sizeof(dbg), "Render fetch srcStatus=%d dstStatus=%d",
                  (int) srcSt, (int) dstSt);
    logLine(dbg);

    // Units: percents become frame units. The render scale maps them to pixels.
    // Use the same metrics as the RoD action so the canvas includes the full
    // outward reach of the stroke and glow.
    const barrystroke::StrokeMetrics metrics = barrystroke::strokeMetrics(fp, ext, rscale);
    const double strokeW = metrics.width;
    const double glowSize = metrics.glow;

    const float strokeOpac = (float) std::max(0.0, std::min(1.0, fp.strokeOpacity / 100.0));
    const float glowOpac   = (float) std::max(0.0, std::min(1.0, fp.glowIntensity / 100.0));
    const float strokeF[3]  = { (float) fp.strokeRGB[0],  (float) fp.strokeRGB[1],  (float) fp.strokeRGB[2] };
    const float strokeF2[3] = { (float) fp.strokeRGB2[0], (float) fp.strokeRGB2[1], (float) fp.strokeRGB2[2] };

    const double gradRad = fp.gradAngle * 3.14159265358979323846 / 180.0;
    const double gradCos = std::cos(gradRad);
    const double gradSin = std::sin(gradRad);
    const double dashRad = fp.dashAngle * 3.14159265358979323846 / 180.0;

    if (srcSt == kOfxStatOK && dstSt == kOfxStatOK) {
        // Read the pixel pointer, bounds, row stride and depth of both images.
        // Bounds are addressable pixels; the image RoD is the full frame area
        // and is the correct reference for an opaque video border.
        void *srcData = nullptr, *dstData = nullptr;
        int srcB[4] = { 0, 0, 0, 0 }, dstB[4] = { 0, 0, 0, 0 };
        int frameB[4] = { 0, 0, 0, 0 }, dstFrameB[4] = { 0, 0, 0, 0 };
        int srcRow = 0, dstRow = 0;
        char *srcDepth = nullptr, *dstDepth = nullptr;

        gPropHost->propGetPointer(srcImg, kOfxImagePropData, 0, &srcData);
        gPropHost->propGetPointer(dstImg, kOfxImagePropData, 0, &dstData);
        for (int i = 0; i < 4; ++i) {
            gPropHost->propGetInt(srcImg, kOfxImagePropBounds, i, &srcB[i]);
            gPropHost->propGetInt(dstImg, kOfxImagePropBounds, i, &dstB[i]);
            gPropHost->propGetInt(srcImg, kOfxImagePropRegionOfDefinition, i, &frameB[i]);
            gPropHost->propGetInt(dstImg, kOfxImagePropRegionOfDefinition, i, &dstFrameB[i]);
        }
        const bool haveFrameB = frameB[2] > frameB[0] && frameB[3] > frameB[1];
        if (!haveFrameB) {
            // Older hosts may not expose the image RoD property. Convert the
            // clip RoD using the same pixel aspect ratio as the image.
            frameB[0] = frameB[1] = frameB[2] = frameB[3] = 0;
            for (int i = 0; i < 4; ++i) frameB[i] = srcB[i];
            if (haveSrcRod) {
                double pixelAspect = 1.0;
                gPropHost->propGetDouble(srcImg, kOfxImagePropPixelAspectRatio, 0, &pixelAspect);
                if (!(pixelAspect > 0.0) || !std::isfinite(pixelAspect)) pixelAspect = 1.0;
                frameB[0] = (int) std::floor(srcRod.x1 * rscale[0] / pixelAspect);
                frameB[1] = (int) std::floor(srcRod.y1 * rscale[1]);
                frameB[2] = (int) std::ceil (srcRod.x2 * rscale[0] / pixelAspect);
                frameB[3] = (int) std::ceil (srcRod.y2 * rscale[1]);
            }
        }
        gPropHost->propGetInt(srcImg, kOfxImagePropRowBytes, 0, &srcRow);
        gPropHost->propGetInt(dstImg, kOfxImagePropRowBytes, 0, &dstRow);
        gPropHost->propGetString(srcImg, kOfxImageEffectPropPixelDepth, 0, &srcDepth);
        gPropHost->propGetString(dstImg, kOfxImageEffectPropPixelDepth, 0, &dstDepth);

        // Bytes per pixel: 4 channels (RGBA) times the size of one channel.
        int bpp = 0;
        if (srcDepth && strcmp(srcDepth, kOfxBitDepthFloat) == 0) bpp = 16;
        else if (srcDepth && strcmp(srcDepth, kOfxBitDepthShort) == 0) bpp = 8;
        else if (srcDepth && strcmp(srcDepth, kOfxBitDepthByte) == 0) bpp = 4;

        if (win[2] <= win[0] || win[3] <= win[1]) {
            for (int i = 0; i < 4; ++i) win[i] = dstB[i];
        }
        // The destination, not the source, limits the output canvas. Source
        // pixels outside srcB are transparent and are handled in the pixel loop.
        int x1 = std::max(win[0], dstB[0]);
        int y1 = std::max(win[1], dstB[1]);
        int x2 = std::min(win[2], dstB[2]);
        int y2 = std::min(win[3], dstB[3]);

        std::snprintf(dbg, sizeof(dbg),
                      "Render geometry srcB=%d,%d,%d,%d dstB=%d,%d,%d,%d "
                      "frameB=%d,%d,%d,%d dstFrameB=%d,%d,%d,%d "
                      "write=%d,%d,%d,%d bpp=%d",
                      srcB[0], srcB[1], srcB[2], srcB[3],
                      dstB[0], dstB[1], dstB[2], dstB[3],
                      frameB[0], frameB[1], frameB[2], frameB[3],
                      dstFrameB[0], dstFrameB[1], dstFrameB[2], dstFrameB[3],
                      x1, y1, x2, y2, bpp);
        logLine(dbg);

        if (srcData && dstData && bpp > 0 && srcDepth && dstDepth && strcmp(srcDepth, dstDepth) == 0) {
            // Stroke geometry, in frame units. The stroke follows the alpha edge.
            const double strokeSoft = metrics.softness;
            const double band = strokeBand(strokeW, fp.strokePos, strokeSoft, true);
            const double maxDistFrame = band + strokeSoft + glowSize;
            const double maxDistPx = maxDistFrame * rscale[0];

            // Distance field over the render window expanded by the stroke reach,
            // so pixels near the window edge still get a correct distance.
            static thread_local std::vector<unsigned char> mask;
            static thread_local std::vector<float> dist;
            int ex1 = x1, ey1 = y1, ew = 0;
            bool haveDist = false;
            bool haveClip = false;
            // Corner radius of the opening, in pixels, before the subject clamp.
            // Computed here because the region has to be widened by it too: the
            // dilation reaches `radius` outside the eroded shape, which can be
            // further out than the stroke does.
            const float radiusBase = (float)((fp.roundness / 100.0) * ext[1] * 0.0625 * rscale[0]);
            if (bpp == 16 && (band > 0.0 || fp.roundImage) && x2 > x1 && y2 > y1) {
                int margin = (int) std::ceil(maxDistPx) + 2;
                if (fp.roundImage && radiusBase > 0.5f)
                    margin += (int) std::ceil(radiusBase) + 2;
                // Include both the output window and the complete source RoD.
                // Do not clamp to srcB: Outside strokes need pixels beyond the
                // addressable source image as well as beyond the render window.
                ex1 = std::min(x1 - margin, frameB[0]);
                ey1 = std::min(y1 - margin, frameB[1]);
                int ex2 = std::max(x2 + margin, frameB[2]);
                int ey2 = std::max(y2 + margin, frameB[3]);
                ew = ex2 - ex1;
                int eh = ey2 - ey1;
                if (ew > 0 && eh > 0) {
                    mask.assign((size_t) ew * (size_t) eh, 0);
                    bool frameIn = false, frameOut = false;
                    // Bounding box of the visible (inside) pixels IN THE RENDER
                    // WINDOW, used to keep the Roundness radius from eroding the
                    // subject away. The window bounds it, not the widened region:
                    // widening must not quietly loosen the clamp.
                    const int winW = x2 - x1, winH = y2 - y1;
                    int inMinX = winW, inMaxX = -1, inMinY = winH, inMaxY = -1;
                    for (int y = ey1; y < ey2; ++y) {
                        const char *srcRowBase = nullptr;
                        if (y >= srcB[1] && y < srcB[3])
                            srcRowBase = (const char *) srcData
                                + (std::ptrdiff_t)(y - srcB[1]) * srcRow;
                        unsigned char *mp = &mask[(size_t)(y - ey1) * (size_t) ew];
                        for (int x = 0; x < ew; ++x) {
                            const int gx = ex1 + x;
                            const float *sp = nullptr;
                            if (srcRowBase && gx >= srcB[0] && gx < srcB[2])
                                sp = (const float *) (srcRowBase
                                    + (std::ptrdiff_t)(gx - srcB[0]) * bpp);
                            const bool inside = sp && sp[3] > 0.5f;
                            mp[x] = inside ? 1 : 0;
                            const bool inFrame = gx >= frameB[0] && gx < frameB[2] &&
                                                 y >= frameB[1] && y < frameB[3];
                            if (inside) {
                                if (inFrame) frameIn = true;
                                // Position relative to the render window.
                                const int wx = gx - x1, wy = y - y1;
                                if (wx >= 0 && wx < winW) {
                                    if (wx < inMinX) inMinX = wx;
                                    if (wx > inMaxX) inMaxX = wx;
                                }
                                if (wy >= 0 && wy < winH) {
                                    if (wy < inMinY) inMinY = wy;
                                    if (wy > inMaxY) inMaxY = wy;
                                }
                            } else {
                                // Missing pixels are transparent for drawing, but
                                // are not evidence of an alpha edge inside the RoD.
                                // The explicit full-RoD fetch should provide them.
                                if (inFrame && sp) frameOut = true;
                            }
                        }
                    }
                    const bool opaqueFrame = frameIn && !frameOut;
                    const bool alphaEdge = frameIn && frameOut;
                    std::snprintf(dbg, sizeof(dbg),
                                  "Render classify frameIn=%d frameOut=%d opaque=%d alpha=%d "
                                  "field=%d,%d,%d,%d",
                                  (int) frameIn, (int) frameOut, (int) opaqueFrame, (int) alphaEdge,
                                  ex1, ey1, ex2, ey2);
                    logLine(dbg);
                    float radiusPx = radiusBase;
                    if (opaqueFrame) {
                        // The opaque reference is the complete RoD rectangle, not
                        // a cropped visible-pixel bounding box.
                        const double halfW = 0.5 * (double)(frameB[2] - frameB[0]);
                        const double halfH = 0.5 * (double)(frameB[3] - frameB[1]);
                        const double maxSafe = 0.45 * std::min(halfW, halfH);
                        if (radiusPx > maxSafe)
                            radiusPx = (float) maxSafe;
                    } else if (inMaxX >= inMinX && inMaxY >= inMinY) {
                        const double halfW = 0.5 * (double)(inMaxX - inMinX + 1);
                        const double halfH = 0.5 * (double)(inMaxY - inMinY + 1);
                        const double maxSafe = 0.45 * std::min(halfW, halfH);
                        if (radiusPx > maxSafe)
                            radiusPx = (float) maxSafe;
                    }
                    // A transparent source uses its alpha edge. A source with no
                    // transparent pixels inside its RoD uses the frame border.
                    if (alphaEdge) {
                        dist.assign((size_t) ew * (size_t) eh, 0.0f);
                        // Corner radius of the opening, in pixels.
                        //
                        // Roundness is a percentage of the frame height, and
                        // 100% means a radius of a quarter of the height (like
                        // Figma's radius-as-% on the shorter side). So this is
                        // simply (roundness/100) * ext[1] * 0.25.
                        //
                        // It used to read (roundness/100) * (ext[1]/100) * 0.25,
                        // dividing by 100 twice, which capped the radius at
                        // 0.25% of the frame height: 2.7px at 1080p, 10.8px at 4K.
                        // Because alphaDistanceRounded() ignores a radius of
                        // half a pixel or less, the control did nothing at all
                        // below 18.5% at 1080p (9.3% at UHD, 4.6% at 8K) and was
                        // barely visible above it.
                        //
                        // ext[1] is in canonical units, so rscale maps it to the
                        // pixels actually being rendered (proxy modes included).
                        //
                        // The coefficient is 0.0625 (= 25% of the height at
                        // 100%), not 0.25. An opening erases everything thinner
                        // than twice its radius, so the old 0.25 allowed a
                        // setting to remove features up to half the frame height
                        // and swallow the subject entirely - the stroke then
                        // appeared to vanish around 85%, which looked like a bug.
                        // At 0.0625 the worst case removes features thinner than
                        // 12.5% of the height, which is strong rounding without
                        // destroying ordinary subjects.
                        //
                        // The radius was capped at 45% of the subject's smaller
                        // half-extent a moment ago: an opening erases anything
                        // thinner than twice its radius, so a radius at or
                        // beyond that half-extent removes the whole subject and
                        // the stroke vanishes with no explanation. The worst
                        // case is now a heavily rounded outline, never an empty
                        // frame.
                        alphaDistanceRounded(mask.data(), ew, eh, (float) (maxDistPx + 1.0), radiusPx, dist.data(), mask.data());
                        // mask[] is now the rounded shape, so it serves both
                        // as the stroke's reference and as the picture's cut.
                        haveClip = fp.roundImage != 0;
                        haveDist = true;
                    } else if (opaqueFrame) {
                        // Keep the actual RoD border fixed for all three positions.
                        // strokeCentre() supplies the Inside/Center/Outside offset;
                        // no additional frame inset is applied here.
                        dist.assign((size_t) ew * (size_t) eh, 0.0f);
                        // Roundness used to be ignored in this branch, because
                        // an opening needs an outside and opaque footage has
                        // none: the frame border is the outline, not an alpha
                        // edge. The rectangle is rounded directly instead, so
                        // opaque video rounds like anything else.
                        //
                        // Near a corner (both distances below the radius) the
                        // distance is measured to a circular arc, otherwise it
                        // is the plain Chebyshev distance. With a radius of 0
                        // the second form is the whole answer, so this is
                        // exactly the old square-cornered rectangle.
                        const double rr = (double) radiusPx;
                        for (int y = ey1; y < ey2; ++y) {
                            const double ey = (double)(std::min(y - frameB[1], frameB[3] - 1 - y) + 1);
                            float *dpRow = &dist[(size_t)(y - ey1) * (size_t) ew];
                            unsigned char *mpRow = &mask[(size_t)(y - ey1) * (size_t) ew];
                            for (int x = 0; x < ew; ++x) {
                                int gx = ex1 + x;
                                const double ex = (double)(std::min(gx - frameB[0], frameB[2] - 1 - gx) + 1);
                                double d;
                                if (rr > 0.0 && ex < rr && ey < rr)
                                    d = rr - std::hypot(rr - ex, rr - ey);
                                else
                                    d = std::min(ex, ey);
                                mpRow[x] = (d > 0.0) ? 1 : 0;
                                dpRow[x] = (float) std::fabs(d);
                            }
                        }
                        haveClip = fp.roundImage != 0;
                        haveDist = true;
                    }
                }
            }

            std::snprintf(dbg, sizeof(dbg),
                          "Render distance haveDist=%d haveClip=%d field=%d,%d width=%d",
                          (int) haveDist, (int) haveClip, ex1, ey1, ew);
            logLine(dbg);

            for (int y = y1; y < y2; ++y) {
                const char *srcRowBase = nullptr;
                if (y >= srcB[1] && y < srcB[3])
                    srcRowBase = (const char *) srcData
                        + (std::ptrdiff_t)(y - srcB[1]) * srcRow;
                char *d = (char *) dstData
                    + (std::ptrdiff_t)(y - dstB[1]) * dstRow
                    + (std::ptrdiff_t)(x1 - dstB[0]) * bpp;
                if (x2 > x1) {
                    if (bpp == 16) {
                        // Float RGBA, premultiplied. The stroke is drawn over the picture.
                        float *dp = (float *) d;
                        const float *distRow = haveDist
                            ? &dist[(size_t)(y - ey1) * (size_t) ew + (size_t)(x1 - ex1)] : nullptr;
                        const unsigned char *maskRow = haveDist
                            ? &mask[(size_t)(y - ey1) * (size_t) ew + (size_t)(x1 - ex1)] : nullptr;
                        const unsigned char *clipRow = (haveDist && haveClip) ? maskRow : nullptr;
                        const double cx = 0.5 * (x1 + x2);
                        const double cy = 0.5 * (y1 + y2);
                        const double halfSpan = std::max(1.0, 0.5 * std::hypot((double)(x2 - x1), (double)(y2 - y1)));
                        const double dashDuty = std::max(0.0, std::min(1.0, fp.dashRatio / 100.0));
                        const double kTwoPi = 6.28318530717958647692;
                        for (int x = 0; x < x2 - x1; ++x) {
                            const int gx = x1 + x;
                            const float *sp = nullptr;
                            if (srcRowBase && gx >= srcB[0] && gx < srcB[2])
                                sp = (const float *) (srcRowBase
                                    + (std::ptrdiff_t)(gx - srcB[0]) * bpp);
                            if (sp) {
                                dp[0] = sp[0];
                                dp[1] = sp[1];
                                dp[2] = sp[2];
                                dp[3] = sp[3];
                            } else {
                                // The expanded canvas is transparent black where
                                // the source RoD has no addressable pixel.
                                dp[0] = dp[1] = dp[2] = dp[3] = 0.0f;
                            }
                            if (clipRow) {
                                // Round the image too: drop everything outside
                                // the rounded shape. The distance doubles as a
                                // one-pixel coverage ramp, so the new edge is
                                // antialiased instead of stair-stepped.
                                const double cd = clipRow[x] ? (double) distRow[x]
                                                             : -(double) distRow[x];
                                const float cov = roundedCoverage(cd);
                                if (cov <= 0.0f) {
                                    dp[0] = dp[1] = dp[2] = dp[3] = 0.0f;
                                } else if (cov < 1.0f) {
                                    dp[0] *= cov;
                                    dp[1] *= cov;
                                    dp[2] *= cov;
                                    dp[3] *= cov;
                                }
                            }
                            if (distRow && distRow[x] < (float) maxDistPx) {
                                // Signed distance to the alpha edge: positive inside, negative outside.
                                double sdist = (maskRow[x] ? (double) distRow[x] : -(double) distRow[x]) / rscale[0];

                                float rgb[3] = { strokeF[0], strokeF[1], strokeF[2] };
                                if (fp.colorMode == 1) {
                                    double px = (double)(x1 + x) - cx;
                                    double py = (double) y - cy;
                                    double t = 0.5 + 0.5 * (px * gradCos + py * gradSin) / halfSpan;
                                    t = std::max(0.0, std::min(1.0, t));
                                    rgb[0] = (float)(strokeF[0] * (1.0 - t) + strokeF2[0] * t);
                                    rgb[1] = (float)(strokeF[1] * (1.0 - t) + strokeF2[1] * t);
                                    rgb[2] = (float)(strokeF[2] * (1.0 - t) + strokeF2[2] * t);
                                }

                                // Dash mask (1.0 = visible, 0.0 = gap)
                                float dashMask = 1.0f;
                                float glowDashMask = 1.0f;
                                if (fp.strokeStyle != 0) {
                                    if (dashDuty <= 0.0) {
                                        dashMask = 0.0f;
                                        glowDashMask = 0.0f;
                                    } else if (dashDuty < 1.0) {
                                        double theta = std::atan2((double) y - cy, (double)(x1 + x) - cx) - dashRad;
                                        double u = (theta / kTwoPi + 0.5) * (double) fp.dashCount;
                                        double frac = u - std::floor(u);
                                        if (frac > dashDuty) {
                                            dashMask = 0.0f;
                                            // Softly fade glow past the dash ends instead of a hard radial cut
                                            double gapDist = std::min(frac - dashDuty, 1.0 - frac);
                                            double glowFade = 0.15;
                                            glowDashMask = (gapDist < glowFade) ? (float)(1.0 - gapDist / glowFade) : 0.0f;
                                        } else if (fp.dashCap == 1) {
                                            // True crisp round cap: narrow the stroke width into a semicircle at each end
                                            double edge = std::min(frac, dashDuty - frac);
                                            double capLen = std::min(dashDuty * 0.5, 0.12);
                                            if (edge < capLen && capLen > 1e-5) {
                                                double uCap = 1.0 - edge / capLen; // 1 at tip, 0 at body
                                                double halfW = std::sqrt(std::max(0.0, 1.0 - uCap * uCap));
                                                double dFromCentre = std::fabs(sdist - strokeCentre(strokeW, fp.strokePos));
                                                double rCap = (strokeW * 0.5) * halfW;
                                                double aCap = 0.5 + (rCap - dFromCentre) / strokeSoft;
                                                dashMask = (float) std::max(0.0, std::min(1.0, aCap));
                                            }
                                        }
                                    }
                                }

                                // Glow (outer soft bloom around the stroke)
                                if (fp.glowOn && glowSize > 0.0 && glowOpac > 0.0f && glowDashMask > 0.0f) {
                                    double glowDist = std::fabs(sdist - strokeCentre(strokeW, fp.strokePos)) - strokeW * 0.5;
                                    if (glowDist < glowSize) {
                                        double g = 1.0 - std::max(0.0, glowDist) / glowSize;
                                        float ga = (float)(g * g) * glowOpac * glowDashMask;
                                        compositeStrokeBlend(dp, rgb, ga, fp.blendMode);
                                    }
                                }

                                float sa = strokeAlpha(sdist, strokeW, fp.strokePos, strokeSoft, strokeOpac) * dashMask;
                                compositeStrokeBlend(dp, rgb, sa, fp.blendMode);
                            }
                            dp += 4;
                        }
                    } else {
                        // Short / Byte RGBA: Resolve renders Float, so this is a plain copy.
                        // Still initialise pixels outside the source to transparent black.
                        char *dp = d;
                        for (int x = 0; x < x2 - x1; ++x) {
                            const int gx = x1 + x;
                            if (srcRowBase && gx >= srcB[0] && gx < srcB[2]) {
                                const char *sp = srcRowBase
                                    + (std::ptrdiff_t)(gx - srcB[0]) * bpp;
                                memcpy(dp, sp, (size_t) bpp);
                            } else {
                                memset(dp, 0, (size_t) bpp);
                            }
                            dp += bpp;
                        }
                    }
                }
            }
            result = kOfxStatOK;
        }
    }

    // Every image we fetched must be released before Render returns.
    if (srcSt == kOfxStatOK) gEffectHost->clipReleaseImage(srcImg);
    if (dstSt == kOfxStatOK) gEffectHost->clipReleaseImage(dstImg);
    return result;
}
