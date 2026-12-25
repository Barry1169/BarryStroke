// StrokeTest.cpp
// Standalone check of Stroke.h (the stroke band / alpha / blend maths) and of
// how it uses AlphaDist.h distances. No OpenFX, no Resolve, no SDK.
//
// Build and run with CMake (recommended):
//   cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure
// Or compile directly, on any platform:
//   c++ -std=c++17 -O2 -I../src StrokeTest.cpp -o StrokeTest && ./StrokeTest
#include <cstdio>
#include <cmath>
#include <vector>
#include "Stroke.h"
#include "AlphaDist.h"

static int gFails = 0, gChecks = 0;
static void check(const char *name, bool ok)
{
    ++gChecks;
    if (!ok) { ++gFails; std::printf("FAIL %s\n", name); }
}
static bool near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

int main()
{
    // ---- band: how far the distance maths must reach ----
    check("band center",  near(strokeBand(10.0, kStrokeCenter, 2.0, true), 6.0, 1e-9));   // 5 + 1
    check("band inside",  near(strokeBand(10.0, kStrokeInside, 2.0, true), 11.0, 1e-9));  // 10 + 1
    check("band outside", near(strokeBand(10.0, kStrokeOutside, 2.0, true), 11.0, 1e-9));
    check("band zero width", strokeBand(0.0, kStrokeCenter, 2.0, true) == 0.0);
    check("band no shape",   strokeBand(10.0, kStrokeCenter, 2.0, false) == 0.0);

    // ---- centre: middle of the band as a signed distance ----
    check("centre center",  near(strokeCentre(10.0, kStrokeCenter), 0.0, 1e-9));
    check("centre inside",  near(strokeCentre(10.0, kStrokeInside), 5.0, 1e-9));
    check("centre outside", near(strokeCentre(10.0, kStrokeOutside), -5.0, 1e-9));

    // ---- alpha: full on the band middle, fading to 0 at the soft edge ----
    // Width 10, soft 2, opacity 1, Center: middle at sdist 0 -> 1.
    check("alpha middle", near(strokeAlpha(0.0, 10.0, kStrokeCenter, 2.0, 1.0f), 1.0, 1e-6));
    // At the band edge (|sdist| = 5) -> 0.5.
    check("alpha edge", near(strokeAlpha(5.0, 10.0, kStrokeCenter, 2.0, 1.0f), 0.5, 1e-6));
    check("alpha edge out", near(strokeAlpha(-5.0, 10.0, kStrokeCenter, 2.0, 1.0f), 0.5, 1e-6));
    // One soft-width beyond the band edge -> 0.
    check("alpha beyond", strokeAlpha(6.0, 10.0, kStrokeCenter, 2.0, 1.0f) == 0.0f);
    check("alpha beyond out", strokeAlpha(-6.0, 10.0, kStrokeCenter, 2.0, 1.0f) == 0.0f);
    // Inside: middle at +5.
    check("alpha inside mid", near(strokeAlpha(5.0, 10.0, kStrokeInside, 2.0, 1.0f), 1.0, 1e-6));
    check("alpha inside on edge", near(strokeAlpha(0.0, 10.0, kStrokeInside, 2.0, 1.0f), 0.5, 1e-6));
    check("alpha inside outside", strokeAlpha(-2.0, 10.0, kStrokeInside, 2.0, 1.0f) == 0.0f);
    // Outside: middle at -5.
    check("alpha outside mid", near(strokeAlpha(-5.0, 10.0, kStrokeOutside, 2.0, 1.0f), 1.0, 1e-6));
    check("alpha outside on edge", near(strokeAlpha(0.0, 10.0, kStrokeOutside, 2.0, 1.0f), 0.5, 1e-6));
    check("alpha outside inside", strokeAlpha(2.0, 10.0, kStrokeOutside, 2.0, 1.0f) == 0.0f);
    // Opacity scales the result.
    check("alpha opacity", near(strokeAlpha(0.0, 10.0, kStrokeCenter, 2.0, 0.5f), 0.5, 1e-6));
    // Zero width / zero softness: no stroke.
    check("alpha zero width", strokeAlpha(0.0, 0.0, kStrokeCenter, 2.0, 1.0f) == 0.0f);
    check("alpha zero soft", strokeAlpha(0.0, 10.0, kStrokeCenter, 0.0, 1.0f) == 0.0f);

    // ---- blend: premultiplied over-composite ----
    {
        float dp[4] = { 0.2f, 0.4f, 0.6f, 0.8f };
        float col[3] = { 1.0f, 0.0f, 0.0f };
        compositeStroke(dp, col, 1.0f);
        check("blend full r", near(dp[0], 1.0, 1e-6));
        check("blend full g", near(dp[1], 0.0, 1e-6));
        check("blend full a", near(dp[3], 1.0, 1e-6));
    }
    {
        float dp[4] = { 0.2f, 0.4f, 0.6f, 0.8f };
        float col[3] = { 1.0f, 1.0f, 1.0f };
        compositeStroke(dp, col, 0.5f);
        check("blend half r", near(dp[0], 0.6, 1e-6));   // 0.2*0.5 + 1*0.5
        check("blend half a", near(dp[3], 0.9, 1e-6));   // 0.8*0.5 + 0.5
    }
    {
        float dp[4] = { 0.2f, 0.4f, 0.6f, 0.8f };
        float col[3] = { 1.0f, 1.0f, 1.0f };
        compositeStroke(dp, col, 0.0f);
        check("blend zero", near(dp[0], 0.2, 1e-6) && near(dp[3], 0.8, 1e-6));
    }

    // ---- blend modes: pin down the dispatch table ----
    // compositeStrokeBlend is what Render.cpp actually calls. The values below
    // are the measured output of the current implementation, so this block
    // locks in existing behaviour rather than asserting fresh intent.
    //
    // Background = premultiplied (0.2, 0.4, 0.6, a=1), stroke = (0.35, 0.7, 0.1).
    // At sa = 1 the result is `blended` (bg and fg mixed by the mode), NOT the
    // bare stroke colour - modes are supposed to differ here.
    {
        struct Expect { int mode; double r, g, b; };
        const Expect expectAtFull[] = {
            { kBlendNormal,   0.3500, 0.7000, 0.1000 },
            { kBlendAdd,      0.5500, 1.0000, 0.7000 },
            { kBlendScreen,   0.4800, 0.8200, 0.6400 },
            { kBlendMultiply, 0.0700, 0.2800, 0.0600 },
            { kBlendOverlay,  0.1400, 0.5600, 0.2800 },
        };
        for (const Expect &e : expectAtFull) {
            float dp[4] = { 0.2f, 0.4f, 0.6f, 1.0f };
            float col[3] = { 0.35f, 0.7f, 0.1f };
            compositeStrokeBlend(dp, col, 1.0f, e.mode);
            char name[72];
            std::snprintf(name, sizeof(name), "blend mode %d at full opacity", e.mode);
            check(name, near(dp[0], e.r, 1e-4) && near(dp[1], e.g, 1e-4)
                     && near(dp[2], e.b, 1e-4) && near(dp[3], 1.0, 1e-6));
        }

        // sa = 0 must be a no-op in every mode, including alpha.
        for (int mode = kBlendNormal; mode <= kBlendOverlay; ++mode) {
            float dp[4] = { 0.2f, 0.4f, 0.6f, 0.8f };
            float col[3] = { 1.0f, 1.0f, 1.0f };
            compositeStrokeBlend(dp, col, 0.0f, mode);
            char name[72];
            std::snprintf(name, sizeof(name), "blend mode %d zero alpha is a no-op", mode);
            check(name, near(dp[0], 0.2, 1e-6) && near(dp[1], 0.4, 1e-6)
                     && near(dp[2], 0.6, 1e-6) && near(dp[3], 0.8, 1e-6));
        }

        // Alpha accumulates as da*(1-sa) + sa for EVERY mode: 0.5*0.75 + 0.25.
        for (int mode = kBlendNormal; mode <= kBlendOverlay; ++mode) {
            float dp[4] = { 0.0f, 0.0f, 0.0f, 0.5f };
            float col[3] = { 1.0f, 1.0f, 1.0f };
            compositeStrokeBlend(dp, col, 0.25f, mode);
            char name[72];
            std::snprintf(name, sizeof(name), "blend mode %d alpha = da*(1-sa)+sa", mode);
            check(name, near(dp[3], 0.625, 1e-6));
        }

        // Transparent background: Normal/Add/Screen take the plain
        // premultiplied path (fg*sa). Measured, not aspirational - see the
        // review notes on the da <= 1e-5 branch in Stroke.h.
        {
            float col[3] = { 0.35f, 0.7f, 0.1f };
            for (int mode = kBlendNormal; mode <= kBlendScreen; ++mode) {
                float dp[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
                compositeStrokeBlend(dp, col, 0.5f, mode);
                char name[72];
                std::snprintf(name, sizeof(name), "blend mode %d on transparent bg", mode);
                check(name, near(dp[0], 0.175, 1e-6) && near(dp[1], 0.35, 1e-6)
                         && near(dp[2], 0.05, 1e-6) && near(dp[3], 0.5, 1e-6));
            }
        }
    }

    // ---- hueShiftRGB: a no-op at 0 turns, and a full turn is identity ----
    {
        float in[3] = { 0.8f, 0.2f, 0.4f };
        float out0[3], out360[3];
        hueShiftRGB(in, 0.0f, out0);
        hueShiftRGB(in, 1.0f, out360);
        check("hue shift 0 turns is identity",
              near(out0[0], 0.8, 1e-5) && near(out0[1], 0.2, 1e-5) && near(out0[2], 0.4, 1e-5));
        check("hue shift 1 turn is identity",
              near(out360[0], 0.8, 1e-5) && near(out360[1], 0.2, 1e-5) && near(out360[2], 0.4, 1e-5));
        // Grey has no hue; shifting must leave it grey.
        float grey[3] = { 0.5f, 0.5f, 0.5f }, outGrey[3];
        hueShiftRGB(grey, 0.33f, outGrey);
        check("hue shift leaves grey alone",
              near(outGrey[0], 0.5, 1e-5) && near(outGrey[1], 0.5, 1e-5) && near(outGrey[2], 0.5, 1e-5));
    }

    // ---- integration: AlphaDist distances feed the stroke alpha ----
    // Square 10x10 inside a 20x20 field. Width 10 Center soft 2: a pixel 2
    // units inside the edge -> alpha 1; a pixel far inside -> alpha 0.
    // Run at roundness 1 (Euclidean) so the distances are true lengths.
    {
        const int W = 20, H = 20;
        std::vector<unsigned char> mask((size_t) W * H, 0);
        for (int y = 5; y < 15; ++y)
            for (int x = 5; x < 15; ++x)
                mask[(size_t) y * W + x] = 1;
        std::vector<float> dist((size_t) W * H, 0.0f);
        alphaDistance(mask.data(), W, H, 100.0f, dist.data(), 1.0f);
        const double strokeW = 10.0, soft = 2.0;
        auto sdistAt = [&](int x, int y) {
            return mask[(size_t) y * W + x] ? (double) dist[(size_t) y * W + x]
                                            : -(double) dist[(size_t) y * W + x];
        };
        // Pixel (6,10): 2 units inside the left edge.
        check("alpha inside edge", near(sdistAt(6, 10), 2.0, 1e-6));
        check("alpha inside full", near(strokeAlpha(sdistAt(6, 10), strokeW, kStrokeCenter, soft, 1.0f), 1.0, 1e-6));
        // Pixel (3,10): 2 units outside the left edge.
        check("alpha outside edge", near(sdistAt(3, 10), -2.0, 1e-6));
        check("alpha outside full", near(strokeAlpha(sdistAt(3, 10), strokeW, kStrokeCenter, soft, 1.0f), 1.0, 1e-6));
        // Pixel (9,10): 5 units inside (centre) -> band edge -> 0.5.
        check("alpha centre half", near(strokeAlpha(sdistAt(9, 10), strokeW, kStrokeCenter, soft, 1.0f), 0.5, 1e-6));
        // Pixel (0,10): 5 units outside -> band edge -> 0.5.
        check("alpha far half", near(strokeAlpha(sdistAt(0, 10), strokeW, kStrokeCenter, soft, 1.0f), 0.5, 1e-6));
    }

    // ---- stroke position moves the band by half a stroke width ----
    // Same geometry, three positions: the peak-alpha distance must shift by
    // exactly +w/2 (Inside) and -w/2 (Outside) relative to Center.
    {
        const double w = 10.0, soft = 2.0;
        // Centre offsets, expressed as signed distances.
        check("position inside peak at +w/2",
              near(strokeAlpha(w * 0.5, w, kStrokeInside, soft, 1.0f), 1.0, 1e-6));
        check("position outside peak at -w/2",
              near(strokeAlpha(-w * 0.5, w, kStrokeOutside, soft, 1.0f), 1.0, 1e-6));
        check("position center peak at 0",
              near(strokeAlpha(0.0, w, kStrokeCenter, soft, 1.0f), 1.0, 1e-6));
        // And they must not overlap where they should not: Inside draws nothing
        // two widths outside the edge.
        check("position inside clips outside the shape",
              strokeAlpha(-w, w, kStrokeInside, soft, 1.0f) == 0.0f);
        check("position outside clips inside the shape",
              strokeAlpha(w, w, kStrokeOutside, soft, 1.0f) == 0.0f);
    }

    // ---- integration: the exact call Render.cpp makes ----
    // Render.cpp:141 calls alphaDistanceRounded(mask, ew, eh, maxDist+1,
    //                                           radiusPx, dist, mask)
    // - i.e. with the SAME buffer as input mask and output mask, and with a
    // radius that is 0 by default. Mirror that here so the real entry point is
    // covered, not just alphaDistance().
    {
        const int W = 20, H = 20;
        std::vector<unsigned char> mask((size_t) W * H, 0);
        for (int y = 5; y < 15; ++y)
            for (int x = 5; x < 15; ++x)
                mask[(size_t) y * W + x] = 1;
        std::vector<unsigned char> original = mask;
        std::vector<float> dist((size_t) W * H, 0.0f);

        // radiusPx = 0 is what the shipped Roundness default produces.
        alphaDistanceRounded(mask.data(), W, H, 100.0f, 0.0f, dist.data(), mask.data());

        check("rounded(r=0) in-place leaves mask intact", mask == original);

        // Signed distance -> stroke alpha, as Render.cpp does.
        auto signedAt = [&](int x, int y) {
            return mask[(size_t) y * W + x] ? (double) dist[(size_t) y * W + x]
                                            : -(double) dist[(size_t) y * W + x];
        };
        check("render path: 1px outside edge", near(signedAt(4, 10), -1.0, 1e-6));
        check("render path: 1px inside edge", near(signedAt(5, 10), 1.0, 1e-6));
        // A width-10 Center stroke covers the band |sdist| < 5.
        check("render path: covered 2px outside",
              strokeAlpha(signedAt(3, 10), 10.0, kStrokeCenter, 2.0, 1.0f) > 0.0f);
        // The band edge sits at |sdist| = w/2, so a width-6 stroke (half-width
        // 3) leaves the centre of this square uncovered at |sdist| = 5.
        check("render path: uncovered deep inside",
              strokeAlpha(signedAt(9, 10), 6.0, kStrokeCenter, 2.0, 1.0f) == 0.0f);
    }

    // ---- Roundness -> corner radius mapping ----
    // Render.cpp computes the opening radius as
    //     radiusPx = (roundness / 100) * projectHeight * 0.0625 * renderScale
    // and then clamps it to 45% of the subject's smaller half-extent so no
    // setting can erode the subject away.
    //
    // 0.0625 is deliberate: an opening erases anything thinner than twice its
    // radius, so a larger coefficient lets a high Roundness swallow the whole
    // subject and the stroke appears to vanish. That was the reported symptom
    // at ~85% when the coefficient was 0.25.
    {
        auto radiusFor = [](double roundness, double height, double scale) {
            return (roundness / 100.0) * height * 0.0625 * scale;
        };
        check("roundness 100% at 1080p = 67.5 px",
              near(radiusFor(100.0, 1080.0, 1.0), 67.5, 1e-9));
        check("roundness 50% at 1080p = 33.75 px",
              near(radiusFor(50.0, 1080.0, 1.0), 33.75, 1e-9));
        check("roundness 0% is a no-op", radiusFor(0.0, 1080.0, 1.0) == 0.0);
        check("roundness scales with frame height",
              near(radiusFor(50.0, 2160.0, 1.0), 2.0 * radiusFor(50.0, 1080.0, 1.0), 1e-9));
        check("roundness follows render scale",
              near(radiusFor(100.0, 1080.0, 0.5), 33.75, 1e-9));
        // Every non-zero setting must clear the half-pixel floor below which
        // alphaDistanceRounded ignores the radius entirely.
        bool alwaysVisible = true;
        for (double r : {1.0, 5.0, 10.0, 25.0, 50.0, 100.0})
            if (radiusFor(r, 1080.0, 1.0) <= 0.5) alwaysVisible = false;
        check("every non-zero roundness is visible at 1080p", alwaysVisible);

        // The clamp that guarantees the stroke cannot be eroded away.
        auto clampRadius = [](double radiusPx, int subjW, int subjH) {
            const double halfW = 0.5 * (double) subjW;
            const double halfH = 0.5 * (double) subjH;
            const double maxSafe = 0.45 * std::min(halfW, halfH);
            return radiusPx > maxSafe ? maxSafe : radiusPx;
        };
        // A small subject gets its radius capped well below the frame-based one.
        check("clamp caps a small subject", clampRadius(67.5, 100, 100) < 67.5);
        // A thin bar is capped by its thin dimension, not its long one.
        check("clamp uses the smaller extent", near(clampRadius(67.5, 1900, 40), 9.0, 1e-9));
        // A large subject is left alone.
        check("clamp leaves a large subject alone", near(clampRadius(67.5, 1900, 1000), 67.5, 1e-9));
        // Guarantee: the capped radius can never reach the extent that would
        // erase the shape (an opening removes anything thinner than 2*radius).
        bool neverErases = true;
        for (int extent : {4, 20, 100, 1080}) {
            const double r = clampRadius(1e6, extent, extent);
            if (2.0 * r >= (double) extent) neverErases = false;
        }
        check("clamped radius can never erase the subject", neverErases);
    }

    // ---- Round the image too: cutting the picture to the rounded outline ----
    // The stroke follows the rounded shape either way. Whether the *picture* is
    // cut to it as well is a separate switch, off by default so the effect keeps
    // its old "draw on top of the input" behaviour.
    {
        // One-pixel coverage ramp: 0 outside, 1 well inside, and the pixel that
        // straddles the new edge is partly transparent.
        check("coverage outside is 0",   roundedCoverage(-2.0) == 0.0f);
        check("coverage on the edge is half", near(roundedCoverage(0.0), 0.5, 1e-6));
        check("coverage inside is 1",    roundedCoverage(2.0) == 1.0f);
        check("coverage never exceeds 1", roundedCoverage(1e6) == 1.0f);
        check("coverage never goes below 0", roundedCoverage(-1e6) == 0.0f);
        check("coverage is monotonic",
              roundedCoverage(-0.4) < roundedCoverage(0.1) &&
              roundedCoverage(0.1) < roundedCoverage(0.6));

        // With Roundness 0 the rounded mask must be the input mask exactly,
        // otherwise turning the switch on would still alter the picture.
        const int w = 64, h = 48;
        std::vector<unsigned char> mask((size_t) w * h, 0), out((size_t) w * h, 1);
        for (int y = 8; y < 32; ++y)
            for (int x = 8; x < 40; ++x)
                mask[(size_t) y * w + x] = 1;
        roundedMask(mask.data(), w, h, 0.0f, out.data());
        bool same = true;
        for (size_t i = 0; i < mask.size(); ++i)
            if (mask[i] != out[i]) same = false;
        check("roundImage with roundness 0 leaves the mask untouched", same);

        // A real radius must bite the corners of a square and keep its middle.
        std::vector<unsigned char> rounded((size_t) w * h, 0);
        roundedMask(mask.data(), w, h, 6.0f, rounded.data());
        check("rounded mask clears the corner", rounded[(size_t) 8 * w + 8] == 0);
        check("rounded mask keeps the centre", rounded[(size_t) 20 * w + 24] == 1);
        // ... and it may only ever remove pixels, never add any.
        bool subset = true;
        for (size_t i = 0; i < mask.size(); ++i)
            if (rounded[i] && !mask[i]) subset = false;
        check("rounded mask never grows the shape", subset);
    }

    std::printf("%d checks, %d failures\n", gChecks, gFails);
    std::printf("%s\n", gFails == 0 ? "ALL PASSED" : "SOME FAILED");
    return gFails == 0 ? 0 : 1;
}
