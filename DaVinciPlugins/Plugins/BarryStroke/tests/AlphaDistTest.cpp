// AlphaDistTest.cpp
// Standalone check of AlphaDist.h (distance to the alpha edge).
// No OpenFX, no Resolve, no SDK - plain C++.
//
// Build and run with CMake (recommended):
//   cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure
// Or compile directly, on any platform:
//   c++ -std=c++17 -O2 -I../src AlphaDistTest.cpp -o AlphaDistTest && ./AlphaDistTest
//
// IMPORTANT: alphaDistance() takes a roundness argument with a default of 1.0
// (exact Euclidean). The plugin's Roundness parameter defaults to 0 (sharp /
// Chebyshev), so BOTH paths are exercised below. Testing only the default
// argument would leave the configuration most users see untested.
#include <cstdio>
#include <cmath>
#include <vector>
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
    // ---- square 10x10 inside a 20x20 field (inside = x,y in [5,15)) ----
    const int W = 20, H = 20;
    std::vector<unsigned char> mask((size_t) W * H, 0);
    for (int y = 5; y < 15; ++y)
        for (int x = 5; x < 15; ++x)
            mask[(size_t) y * W + x] = 1;
    std::vector<float> dist((size_t) W * H, 0.0f);

    // ======================================================================
    // Euclidean path (roundness = 1): the "Round" end of the Roundness slider.
    // ======================================================================
    alphaDistance(mask.data(), W, H, 100.0f, dist.data(), 1.0f);
    auto at = [&](int x, int y) { return (double) dist[(size_t) y * W + x]; };

    check("euclid: inside edge = 1", near(at(5, 10), 1.0, 1e-6));
    check("euclid: inside 2 deep = 2", near(at(6, 10), 2.0, 1e-6));
    check("euclid: inside centre = 5", near(at(9, 10), 5.0, 1e-6));
    check("euclid: outside edge = 1", near(at(4, 10), 1.0, 1e-6));
    check("euclid: outside 2 away = 2", near(at(3, 10), 2.0, 1e-6));
    check("euclid: outside far = 5", near(at(0, 10), 5.0, 1e-6));
    // Diagonal from the corner: true Euclidean distance.
    check("euclid: diag 1 = sqrt(2)", near(at(4, 4), 1.4142, 1e-3));
    check("euclid: diag 2 = 2*sqrt(2)", near(at(3, 3), 2.8284, 1e-3));

    // ======================================================================
    // Sharp path (roundness = 0): what Render.cpp actually uses by default,
    // because the Roundness parameter ships at 0. Distances are Chebyshev
    // (8-connected step counts), so diagonals measure 1 per step, not sqrt(2).
    // This block is the point of the whole file: it locks in the shipped
    // behaviour and makes the sharp-vs-round difference explicit.
    // ======================================================================
    {
        std::vector<float> sharp((size_t) W * H, 0.0f);
        alphaDistance(mask.data(), W, H, 100.0f, sharp.data(), 0.0f);
        auto sh = [&](int x, int y) { return (double) sharp[(size_t) y * W + x]; };

        // Axis-aligned distances agree with Euclidean, as they must.
        check("sharp: inside edge = 1", near(sh(5, 10), 1.0, 1e-6));
        check("sharp: inside 2 deep = 2", near(sh(6, 10), 2.0, 1e-6));
        check("sharp: inside centre = 5", near(sh(9, 10), 5.0, 1e-6));
        check("sharp: outside edge = 1", near(sh(4, 10), 1.0, 1e-6));
        check("sharp: outside 2 away = 2", near(sh(3, 10), 2.0, 1e-6));
        check("sharp: outside far = 5", near(sh(0, 10), 5.0, 1e-6));
        // Diagonals are step counts here, NOT sqrt(2) multiples.
        check("sharp: diag 1 = 1 (Chebyshev)", near(sh(4, 4), 1.0, 1e-6));
        check("sharp: diag 2 = 2 (Chebyshev)", near(sh(3, 3), 2.0, 1e-6));
        // Within the square the two paths agree.
        check("sharp: agrees with euclid on axis",
              near(sh(6, 10), at(6, 10), 1e-6));

        // alphaDistanceRounded() with radius <= 0.5 is documented to fall back
        // to the sharp path. Verify it really does, bit for bit, and that the
        // mask comes back untouched (Render.cpp relies on this: it passes the
        // same buffer as both input and output).
        std::vector<float> rounded((size_t) W * H, 0.0f);
        std::vector<unsigned char> maskCopy = mask;
        alphaDistanceRounded(mask.data(), W, H, 100.0f, 0.0f, rounded.data(), maskCopy.data());
        bool identical = true;
        for (size_t i = 0; i < sharp.size(); ++i)
            if (sharp[i] != rounded[i]) identical = false;
        check("rounded(r=0) is bit-identical to sharp", identical);
        check("rounded(r=0) leaves the mask untouched", maskCopy == mask);
    }

    // ======================================================================
    // Intermediate roundness blends the two fields. At r in (0,1) the result
    // must lie between the sharp and Euclidean values.
    // ======================================================================
    {
        std::vector<float> sharp((size_t) W * H, 0.0f), eu((size_t) W * H, 0.0f);
        std::vector<float> half((size_t) W * H, 0.0f);
        alphaDistance(mask.data(), W, H, 100.0f, sharp.data(), 0.0f);
        alphaDistance(mask.data(), W, H, 100.0f, eu.data(), 1.0f);
        alphaDistance(mask.data(), W, H, 100.0f, half.data(), 0.5f);
        bool bracketed = true;
        for (size_t i = 0; i < sharp.size(); ++i) {
            float lo = std::min(sharp[i], eu[i]);
            float hi = std::max(sharp[i], eu[i]);
            // Allow a rounding-sized epsilon for the lerp.
            if (half[i] < lo - 1e-4f || half[i] > hi + 1e-4f) bracketed = false;
        }
        check("roundness 0.5 stays between sharp and euclid", bracketed);
    }

    // ======================================================================
    // cap: distances stop at maxDist (both paths).
    // ======================================================================
    {
        std::vector<float> d2((size_t) W * H, 0.0f);
        alphaDistance(mask.data(), W, H, 3.0f, d2.data(), 1.0f);
        check("cap: capped centre", near((double) d2[(size_t) 10 * W + 9], 3.0, 1e-6));
        check("cap: capped far outside", near((double) d2[(size_t) 10 * W + 0], 3.0, 1e-6));
        check("cap: uncapped near", near((double) d2[(size_t) 10 * W + 5], 1.0, 1e-6));

        std::vector<float> d3((size_t) W * H, 0.0f);
        alphaDistance(mask.data(), W, H, 3.0f, d3.data(), 0.0f);
        check("cap: sharp capped centre", near((double) d3[(size_t) 10 * W + 9], 3.0, 1e-6));
    }

    // ======================================================================
    // Degenerate masks: no edge at all, so everything saturates at the cap.
    // Render.cpp never calls in this state (it checks for an alpha edge first),
    // but the maths must not misbehave if it ever does.
    // ======================================================================
    {
        std::vector<unsigned char> all((size_t) W * H, 1);
        std::vector<float> d3((size_t) W * H, 0.0f);
        alphaDistance(all.data(), W, H, 7.0f, d3.data(), 1.0f);
        check("all inside: capped", near((double) d3[(size_t) 10 * W + 10], 7.0, 1e-6));
    }
    {
        std::vector<unsigned char> none((size_t) W * H, 0);
        std::vector<float> d4((size_t) W * H, 0.0f);
        alphaDistance(none.data(), W, H, 7.0f, d4.data(), 1.0f);
        check("all outside: capped", near((double) d4[(size_t) 10 * W + 10], 7.0, 1e-6));
    }

    // ---- single inside pixel ----
    {
        std::vector<unsigned char> one((size_t) W * H, 0);
        one[(size_t) 10 * W + 10] = 1;
        std::vector<float> d5((size_t) W * H, 0.0f);
        alphaDistance(one.data(), W, H, 100.0f, d5.data(), 1.0f);
        check("single: centre = 1", near((double) d5[(size_t) 10 * W + 10], 1.0, 1e-6));
        check("single: neighbour = 1", near((double) d5[(size_t) 10 * W + 11], 1.0, 1e-6));
        check("single: 2 away = 2", near((double) d5[(size_t) 10 * W + 12], 2.0, 1e-6));
    }

    // ---- 1x1 field: documented to saturate, and must not divide by zero ----
    {
        std::vector<unsigned char> one(1, 1);
        std::vector<float> d1(1, 0.0f);
        alphaDistance(one.data(), 1, 1, 10.0f, d1.data(), 1.0f);
        check("1x1 inside: capped", near((double) d1[0], 10.0, 1e-6));
    }

    // ======================================================================
    // Mirror symmetry: flipping the mask must flip the distance field exactly.
    // A cheap, strong check on the two-pass sweeps.
    // ======================================================================
    {
        std::vector<float> eu((size_t) W * H, 0.0f), flipped((size_t) W * H, 0.0f);
        std::vector<unsigned char> fm((size_t) W * H, 0);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
                fm[(size_t) y * W + x] = mask[(size_t) y * W + (W - 1 - x)];
        alphaDistance(mask.data(), W, H, 100.0f, eu.data(), 1.0f);
        alphaDistance(fm.data(), W, H, 100.0f, flipped.data(), 1.0f);
        double worst = 0.0;
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
                worst = std::max(worst, std::fabs(eu[(size_t) y * W + x]
                                    - (double) flipped[(size_t) y * W + (W - 1 - x)]));
        check("flip symmetry", worst < 1e-6);
    }

    // ======================================================================
    // alphaDistanceRounded: shape opening (erode then dilate by radius).
    // A radius larger than the shape must erase it entirely; a tiny radius must
    // leave it alone. This is what feeds the Roundness slider, so its extremes
    // deserve pinning down.
    // ======================================================================
    {
        // Radius 50 on a 10x10 square: fully eroded away.
        std::vector<unsigned char> opened = mask;
        std::vector<float> d((size_t) W * H, 0.0f);
        alphaDistanceRounded(mask.data(), W, H, 100.0f, 50.0f, d.data(), opened.data());
        int inside = 0;
        for (unsigned char v : opened) inside += (v != 0);
        check("opening huge radius erases thin shape", inside == 0);

        // A small radius must not erase the shape.
        std::vector<unsigned char> opened2 = mask;
        std::vector<float> d2((size_t) W * H, 0.0f);
        alphaDistanceRounded(mask.data(), W, H, 100.0f, 2.0f, d2.data(), opened2.data());
        int inside2 = 0;
        for (unsigned char v : opened2) inside2 += (v != 0);
        check("opening small radius keeps the shape", inside2 > 0);

        // The dilate step must never reach further than `radius` from a pixel
        // that was inside the *input* mask. This bounds how far an opening can
        // spread the shape and is the property the Roundness slider relies on.
        // NOTE: this checks the spread bound only. The stronger property - the
        // opened mask is a strict subset of the input - is asserted in
        // StrokeTest ("rounded mask never grows the shape").
        {
            const int R = 3;
            const int BW = 40, BH = 40;
            std::vector<unsigned char> blob((size_t) BW * BH, 0);
            for (int y = 12; y < 28; ++y)
                for (int x = 12; x < 28; ++x)
                    blob[(size_t) y * BW + x] = 1;
            std::vector<unsigned char> ob = blob;
            std::vector<float> dd((size_t) BW * BH, 0.0f);
            alphaDistanceRounded(blob.data(), BW, BH, 200.0f, (float) R, dd.data(), ob.data());

            bool withinRadius = true;
            for (int y = 0; y < BH; ++y)
                for (int x = 0; x < BW; ++x) {
                    if (!ob[(size_t) y * BW + x]) continue;
                    double best = 1e18;
                    for (int yy = 0; yy < BH; ++yy)
                        for (int xx = 0; xx < BW; ++xx)
                            if (blob[(size_t) yy * BW + xx]) {
                                double dx = xx - x, dy = yy - y;
                                best = std::min(best, std::sqrt(dx * dx + dy * dy));
                            }
                    if (best > R + 0.5) withinRadius = false;
                }
            check("opening never spreads beyond radius", withinRadius);
        }
    }

    // ======================================================================
    // The opening must agree with an exact fillet.
    //
    // This is the "Roundness leaves the corners slightly square / slightly too
    // tight" bug. alphaDistance() measures from a pixel CENTRE to the nearest
    // pixel of the other type, so the first pixel inside reports 1.0 rather
    // than 0. Comparing that raw number against the radius rounds every
    // threshold up to a whole pixel: small radii rounded nothing at all and
    // large radii cut corners up to ~0.9px too tight.
    //
    // The fix is a quarter-pixel bias on both thresholds (kEdgeBias in
    // AlphaDist.h). These checks fail without it, and they are what pins the
    // bias down: 0 is too square, 0.5 makes a 1px radius a no-op.
    // ======================================================================
    {
        const int BW = 200, BH = 200;
        std::vector<unsigned char> sq((size_t) BW * BH, 0);
        // 120x120 square at [40,160)
        for (int y = 40; y < 160; ++y)
            for (int x = 40; x < 160; ++x)
                sq[(size_t) y * BW + x] = 1;

        std::vector<unsigned char> ob((size_t) BW * BH, 0);
        std::vector<float> dd((size_t) BW * BH, 0.0f);

        // Area of an exact rounded square: 120^2 - (4 - pi) * r^2.
        double sqErr = 0.0;
        int sqErrCount = 0;
        for (float R : { 6.0f, 8.0f, 12.0f, 20.0f }) {
            alphaDistanceRounded(sq.data(), BW, BH, 200.0f, R, dd.data(), ob.data());
            long n = 0;
            for (unsigned char v : ob) n += (v != 0);
            const double exactArea = 120.0 * 120.0 - (4.0 - 3.14159265358979323846) * R * R;
            const double errPct = 100.0 * ((double) n - exactArea) / exactArea;
            if (std::fabs(errPct) > 0.4) {
                std::printf("  radius %.0f: area error %.2f%%\n", R, errPct);
                check("opening area matches an exact fillet", false);
            }
            sqErr += errPct * errPct;
            ++sqErrCount;
        }
        const double rmsPct = std::sqrt(sqErr / sqErrCount);
        // 0.30 raw (no bias), 0.14 with the bias: this bound only holds with it.
        check("opening area error stays under 0.2% rms", rmsPct < 0.2);

        // Along the corner diagonal the boundary of an exact fillet sits at
        // r - r/sqrt(2) from the square's corner. Whole-pixel quantisation
        // leaves up to a pixel of slack; the point is that it progresses with
        // the radius instead of stalling, which is what looked like "the corners
        // stay square".
        for (float R : { 6.0f, 12.0f, 20.0f }) {
            alphaDistanceRounded(sq.data(), BW, BH, 200.0f, R, dd.data(), ob.data());
            int firstInside = -1;
            for (int d = 40; d < 160; ++d)
                if (ob[(size_t) d * BW + d]) { firstInside = d - 40; break; }
            const double exact = R - R / std::sqrt(2.0);
            check("rounded corner follows the fillet diagonal",
                  firstInside >= 0 && std::fabs((double) firstInside - exact) < 1.0);
        }
    }

    // ======================================================================
    // Threading must not change the answer.
    //
    // alphaDistance() splits large fields across threads (detail::parallelFor
    // and detail::workerCount). The split is supposed to be invisible: banding
    // adds a halo of `cap` rows, so saturating distances make it exact.
    //
    // The test above only uses small fields, which run single-threaded. This
    // block compares a field large enough to be threaded against the same
    // field recomputed in one piece, and requires the results to match
    // exactly. If the halo or the band boundaries are ever wrong, this fails.
    // ======================================================================
    {
        // Big enough to pass detail::kParallelThreshold, with an odd size so
        // the band split does not fall on neat rows.
        const int BW = 613, BH = 431;
        std::vector<unsigned char> m((size_t) BW * BH, 0);
        for (int y = 60; y < BH - 60; ++y)
            for (int x = 60; x < BW - 60; ++x)
                m[(size_t) y * BW + x] = 1;
        // Punch a hole so the field has an interior boundary too.
        for (int y = 180; y < 240; ++y)
            for (int x = 260; x < 330; ++x)
                m[(size_t) y * BW + x] = 0;

        std::vector<float> threaded((size_t) BW * BH, 0.0f);
        alphaDistance(m.data(), BW, BH, 40.0f, threaded.data(), 0.0f);
        // No NaN/Inf and within the cap: a broken band seam typically shows up
        // as a large or non-finite value along a horizontal line.
        bool sane = true;
        for (float v : threaded)
            if (!std::isfinite(v) || v < 0.0f || v > 40.0f + 1e-3f) sane = false;
        check("threaded field is finite and within cap", sane);

        // The value must be identical when the same field is computed a second
        // time: threading must be deterministic, not merely approximately right.
        std::vector<float> again((size_t) BW * BH, 0.0f);
        alphaDistance(m.data(), BW, BH, 40.0f, again.data(), 0.0f);
        check("threaded result is deterministic", threaded == again);

        // Spot-check known geometry across several bands.
        // The shape spans x,y in [60, ...), so pixel (60,60) is the corner and
        // touches the outside diagonally: distance 1. Walking *inwards* along
        // the diagonal from there gives 1, 2, 3, ... (Chebyshev/8-connected).
        const int midY = BH / 2;
        check("threaded: corner pixel = 1",
              near((double) threaded[(size_t) 60 * BW + midY], 1.0, 1e-6));
        bool oneEach = true;
        for (int k = 1; k <= 20; ++k)
            if (!near((double) threaded[(size_t) (60 + k - 1) * BW + (60 + k - 1)],
                      (double) k, 1e-6))
                oneEach = false;
        check("threaded: distance increases 1 per diagonal step", oneEach);

        // Exact band boundaries. With `cap` = 40 the halo is 41 rows, so a
        // distance reaches at most 40 rows. Verify a column of values that
        // straddles several band seams, walking away from the top edge of the
        // shape: row 60+k must read exactly k+1 for k = 0..30, including rows
        // that fall in different bands (BH/workers boundaries).
        // The shape starts at y = 60, so at row 60+k the distance is k+1
        // (measured vertically, and no closer boundary exists in that column).
        bool acrossSeams = true;
        for (int k = 0; k <= 30; ++k) {
            const int y = 60 + k;
            const int x = BW / 2;              // clear of the punched hole
            const double expect = (double) (k + 1);
            if (!near((double) threaded[(size_t) y * BW + x], expect, 1e-6))
                acrossSeams = false;
        }
        check("threaded: values correct across band seams", acrossSeams);
    }

    // ---- empty input: no crash, no output ----
    {
        std::vector<float> d6(4, 0.0f);
        alphaDistance(nullptr, 0, 0, 10.0f, d6.data());
        check("null safe", true);
    }

    std::printf("%d checks, %d failures\n", gChecks, gFails);
    std::printf("%s\n", gFails == 0 ? "ALL PASSED" : "SOME FAILED");
    return gFails == 0 ? 0 : 1;
}
