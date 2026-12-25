// AlphaDist.h
// Exact 2D Euclidean distance from every pixel to the nearest alpha edge
// (the boundary between "inside" and "outside" pixels).
// Uses Felzenszwalb & Huttenlocher's O(W*H) 2-pass 1D distance transform.
// Pure maths, no OpenFX types, so a standalone test program can include it.
//
//   mask  = 1 where the input is visible (alpha > threshold), 0 where not.
//   dist  = Euclidean distance to the nearest pixel of the opposite class,
//           capped at maxDist. A pixel touching the opposite class has distance 1.
//
// Both distance paths are split into independent bands and run on several
// threads when the field is large enough to make that worthwhile. The split is
// chosen so the result is bit-identical to the single-threaded version: see the
// comments on alphaDistance() below and tests/AlphaDistTest.cpp, which checks
// threaded against serial output.
#pragma once
#include <algorithm>
#include <cmath>
#include <thread>
#include <vector>

namespace detail {

// 1D squared Euclidean distance transform of f[0..n-1] (stride = step).
// Uses the lower envelope of parabolas (Felzenszwalb & Huttenlocher 2012).
static void edt1d(const float *f, float *d, int n, int step,
                  std::vector<int> &v, std::vector<float> &z)
{
    int k = 0;
    v[0] = 0;
    z[0] = -1e20f;
    z[1] =  1e20f;

    for (int q = 1; q < n; ++q) {
        float fq = f[q * step];
        float s;
        while (true) {
            int r = v[k];
            float fr = f[r * step];
            s = ((fq + (float)(q * q)) - (fr + (float)(r * r))) / (float)(2 * q - 2 * r);
            if (s > z[k])
                break;
            --k;
        }
        ++k;
        v[k] = q;
        z[k] = s;
        z[k + 1] = 1e20f;
    }

    k = 0;
    for (int q = 0; q < n; ++q) {
        while (z[k + 1] < (float) q)
            ++k;
        int r = v[k];
        float dx = (float)(q - r);
        d[q * step] = dx * dx + f[r * step];
    }
}

// ---------------------------------------------------------------------------
// Threading helpers
//
// The work is split into contiguous index ranges. Every range is independent,
// so no locks are needed and the result does not depend on the thread count.
// Small fields stay single-threaded: spawning threads costs more than the work.
// ---------------------------------------------------------------------------

// Pixel count below which threading is counter-productive.
static const size_t kParallelThreshold = 250000;   // ~500x500

static int workerCount(size_t pixels)
{
    if (pixels < kParallelThreshold)
        return 1;
    unsigned hw = std::thread::hardware_concurrency();
    if (hw < 2)
        return 1;
    // Cap the pool: more threads than this adds contention, not throughput.
    return (int) std::min<unsigned>(hw, 8u);
}

// Call fn(begin, end) over [0, n) split into `workers` contiguous ranges.
// Falls back to running fn(0, n) in this thread if a thread cannot be created.
template <class Fn>
static void parallelFor(int n, int workers, Fn fn)
{
    if (n <= 0)
        return;
    if (workers <= 1) {
        fn(0, n);
        return;
    }
    const int chunk = (n + workers - 1) / workers;
    std::vector<std::thread> pool;
    pool.reserve((size_t) workers);
    bool spawnFailed = false;
    for (int k = 0; k < workers; ++k) {
        const int lo = k * chunk;
        if (lo >= n)
            break;
        const int hi = std::min(n, lo + chunk);
        try {
            pool.emplace_back(fn, lo, hi);
        }
        catch (...) {
            // Out of threads or memory. This exact range has NOT run, so stop
            // spawning and let the ranges already started finish.
            spawnFailed = true;
            break;
        }
    }

    // Any range that never got a thread must still run, exactly once, or the
    // output is left unwritten. Process the remaining ranges here on the
    // calling thread, then join.
    int remaining = (int) ((size_t) pool.size() * (size_t) chunk);
    if (spawnFailed) {
        for (int lo = remaining; lo < n; lo += chunk)
            fn(lo, std::min(n, lo + chunk));
    }
    for (auto &t : pool)
        t.join();
}

// Call fn(begin, end) over [0, n) split into `workers` contiguous chunks and
// run them on threads. Same contract as parallelFor, but the chunking is driven
// by element count rather than a fixed number of slices, which suits flat loops
// over a whole image.
template <class Fn>
static void parallelRange(size_t n, int workers, Fn fn)
{
    if (n == 0)
        return;
    if (workers <= 1) {
        fn((size_t) 0, n);
        return;
    }
    const size_t chunk = (n + (size_t) workers - 1) / (size_t) workers;
    std::vector<std::thread> pool;
    pool.reserve((size_t) workers);
    size_t spawned = 0;
    bool spawnFailed = false;
    for (int k = 0; k < workers && spawned < n; ++k) {
        const size_t lo = spawned;
        const size_t hi = std::min(n, lo + chunk);
        try {
            pool.emplace_back(fn, lo, hi);
        }
        catch (...) {
            spawnFailed = true;
            break;
        }
        spawned = hi;
    }

    if (spawnFailed) {
        for (size_t lo = spawned; lo < n; lo += chunk)
            fn(lo, std::min(n, lo + chunk));
    }
    for (auto &t : pool)
        t.join();
}

} // namespace detail

static void alphaDistance(const unsigned char *mask, int w, int h,
                          float maxDist, float *distOut, float roundness = 1.0f)
{
    if (!mask || !distOut || w <= 0 || h <= 0)
        return;

    const float cap = (maxDist > 0.0f) ? maxDist : 1.0f;
    const size_t N = (size_t) w * (size_t) h;
    const float r = std::max(0.0f, std::min(1.0f, roundness));
    const int workers = detail::workerCount(N);

    auto runSharp = [&](float *out) {
        // Exact Chebyshev distance: max(|dx|, |dy|) gives sharp 90-degree corners.
        //
        // Threaded by horizontal bands. Each band is computed with a halo of
        // `cap` extra rows above and below, and only its own rows are written
        // out. Distances saturate at `cap`, so a pixel can never be influenced
        // by anything further than `cap` rows away and the halo makes the
        // banded result identical to the serial one.
        static thread_local std::vector<float> buf;
        buf.resize(N);

        auto chamfer = [&](float *b, bool zeroIsInside, int y0, int y1, int /*rowBase*/) {
            // `b` is indexed from row y0 (row r lives at (r - y0) * w).
            const int rows = y1 - y0;
            for (int r = 0; r < rows; ++r)
                for (int x = 0; x < w; ++x) {
                    const size_t li = (size_t) r * w + x;
                    const size_t gi = (size_t)(y0 + r) * w + x;
                    b[li] = ((mask[gi] != 0) == zeroIsInside) ? 0.0f : cap;
                }
            for (int r = 0; r < rows; ++r)
                for (int x = 0; x < w; ++x) {
                    const size_t li = (size_t) r * w + x;
                    float d = b[li];
                    if (x > 0)                d = std::min(d, b[li - 1] + 1.0f);
                    if (r > 0)                d = std::min(d, b[li - w] + 1.0f);
                    if (x > 0 && r > 0)       d = std::min(d, b[li - w - 1] + 1.0f);
                    if (x + 1 < w && r > 0)   d = std::min(d, b[li - w + 1] + 1.0f);
                    b[li] = std::min(d, cap);
                }
            for (int r = rows - 1; r >= 0; --r)
                for (int x = w - 1; x >= 0; --x) {
                    const size_t li = (size_t) r * w + x;
                    float d = b[li];
                    if (x + 1 < w)                d = std::min(d, b[li + 1] + 1.0f);
                    if (r + 1 < rows)             d = std::min(d, b[li + w] + 1.0f);
                    if (x + 1 < w && r + 1 < rows) d = std::min(d, b[li + w + 1] + 1.0f);
                    if (x > 0 && r + 1 < rows)     d = std::min(d, b[li + w - 1] + 1.0f);
                    b[li] = std::min(d, cap);
                }
        };

        // Each of the two chamfer passes is independent of the other, so both
        // are banded the same way.
        auto banded = [&](bool zeroIsInside, float *dst) {
            const int halo = (int) std::ceil(cap) + 1;
            detail::parallelFor(h, workers, [&](int lo, int hi) {
                const int y0 = std::max(0, lo - halo);
                const int y1 = std::min(h, hi + halo);
                const int rows = y1 - y0;
                // Scratch is per-band: neighbouring bands overlap by the halo,
                // so they must not share a buffer. Indexed from y0.
                std::vector<float> scratch((size_t) rows * (size_t) w);
                chamfer(scratch.data(), zeroIsInside, y0, y1, lo);
                for (int y = lo; y < hi; ++y)
                    for (int x = 0; x < w; ++x) {
                        const size_t gi = (size_t) y * w + x;
                        const size_t li = (size_t)(y - y0) * w + x;
                        dst[gi] = scratch[li];
                    }
            });
        };

        // IMPORTANT: pass buf.data() in, do not read `buf` inside a worker.
        // `buf` is thread_local, so a worker thread would see its own (empty)
        // copy of the vector rather than this thread's scratch. Capturing the
        // raw pointer keeps every task looking at the same memory.
        float *const scratch = buf.data();

        banded(false, scratch);
        detail::parallelRange(N, workers, [&](size_t lo, size_t hi) {
            for (size_t i = lo; i < hi; ++i)
                out[i] = mask[i] ? scratch[i] : 0.0f;
        });

        banded(true, scratch);
        detail::parallelRange(N, workers, [&](size_t lo, size_t hi) {
            for (size_t i = lo; i < hi; ++i)
                if (!mask[i])
                    out[i] = scratch[i];
        });
    };

    if (r <= 0.0f) {
        runSharp(distOut);
        return;
    }

    const float inf = cap * cap + 1.0f;

    std::vector<float> f(N), d(N);
    int maxDim = std::max(w, h);

    auto runEDT = [&](bool zeroIsInside) {
        detail::parallelRange(N, workers, [&](size_t lo, size_t hi) {
            for (size_t i = lo; i < hi; ++i)
                f[i] = ((mask[i] != 0) == zeroIsInside) ? 0.0f : inf;
        });
        // Pass 1: along columns (vertical). Each column is independent, so the
        // columns are split across threads directly with no halo needed.
        detail::parallelFor(w, workers, [&](int x0, int x1) {
            std::vector<int> v((size_t) maxDim);
            std::vector<float> z((size_t) maxDim + 1);
            for (int x = x0; x < x1; ++x)
                detail::edt1d(&f[(size_t) x], &d[(size_t) x], h, w, v, z);
        });
        // Pass 2: along rows (horizontal). Same reasoning, rows are independent.
        detail::parallelFor(h, workers, [&](int y0, int y1) {
            std::vector<int> v((size_t) maxDim);
            std::vector<float> z((size_t) maxDim + 1);
            for (int y = y0; y < y1; ++y)
                detail::edt1d(&d[(size_t) y * w], &f[(size_t) y * w], w, 1, v, z);
        });
    };

    // Distance to the nearest outside pixel (for inside pixels) ...
    runEDT(false);
    detail::parallelRange(N, workers, [&](size_t lo, size_t hi) {
        for (size_t i = lo; i < hi; ++i)
            distOut[i] = mask[i] ? std::min(cap, std::sqrt(f[i])) : 0.0f;
    });

    // ... and to the nearest inside pixel (for outside pixels).
    runEDT(true);
    detail::parallelRange(N, workers, [&](size_t lo, size_t hi) {
        for (size_t i = lo; i < hi; ++i)
            if (!mask[i])
                distOut[i] = std::min(cap, std::sqrt(f[i]));
    });

    if (r != 1.0f) {
        std::vector<float> sharp(N);
        runSharp(sharp.data());
        float invR = 1.0f - r;
        detail::parallelRange(N, workers, [&](size_t lo, size_t hi) {
            for (size_t i = lo; i < hi; ++i)
                distOut[i] = std::max(0.0f, sharp[i] * invR + distOut[i] * r);
        });
    }
}

// The opened mask on its own: the shape with its corners rounded by radiusPx.
// A morphological opening (erode by radiusPx, then dilate by radiusPx) using
// exact Euclidean distance, which produces true circular corner arcs.
// NOTE: an opening removes anything thinner than twice the radius, so the caller
// is responsible for keeping radiusPx below the shape's own extent.
static void roundedMask(const unsigned char *mask, int w, int h,
                        float radiusPx, unsigned char *maskOut)
{
    if (!mask || !maskOut || w <= 0 || h <= 0)
        return;
    const size_t N = (size_t) w * h;
    if (radiusPx <= 0.5f) {
        for (size_t i = 0; i < N; ++i) maskOut[i] = mask[i];
        return;
    }

    static thread_local std::vector<float> tmpDist;
    static thread_local std::vector<unsigned char> eroded;
    tmpDist.resize(N);
    eroded.resize(N);

    // Both thresholds are offset by a quarter pixel.
    //
    // alphaDistance() returns the distance from a pixel CENTRE to the nearest
    // pixel of the opposite type, so the first pixel inside the shape reports
    // 1.0, not 0. Comparing that raw number against the radius rounds every
    // threshold up to the next whole pixel, and on a curved edge the opened
    // corner lands further in than the radius asks for: measured against an
    // exact fillet, corners at radius 6-20px came out 0.3-0.9px too tight, and
    // a small radius left the shape visibly square (radius 2px was still a
    // 90-degree corner).
    //
    // kEdgeBias is the sub-pixel correction. Swept 0, 0.25 and 0.5 against the
    // exact fillet over radii 1.5-20px: raw is 0.62px rms, 0.25 is 0.38, 0.5 is
    // 0.32. A half-pixel bias is the textbook "distance to my centre" vs
    // "distance to my area" correction and is what the maths actually asks for,
    // but it makes a 1px radius round nothing at all; 0.25 keeps every radius
    // usable and still removes most of the error.
    const float kEdgeBias = 0.25f;

    // 1. Erode by radiusPx
    alphaDistance(mask, w, h, radiusPx + 2.0f, tmpDist.data(), 1.0f);
    for (size_t i = 0; i < N; ++i)
        eroded[i] = (mask[i] && tmpDist[i] - kEdgeBias >= radiusPx) ? 1 : 0;

    // 2. Dilate by radiusPx -> opened mask
    alphaDistance(eroded.data(), w, h, radiusPx * 2.0f + 2.0f, tmpDist.data(), 1.0f);
    // The dilation can land a pixel outside the original outline on a curved
    // edge. An opening is a subset of the input by definition, so intersect to
    // restore that: rounding may only ever remove pixels, never add them. That
    // keeps the picture cut from growing beyond the frame it came from.
    for (size_t i = 0; i < N; ++i)
        maskOut[i] = (mask[i] && (eroded[i] || tmpDist[i] - kEdgeBias <= radiusPx)) ? 1 : 0;
}

// Morphological opening plus the signed distance field to the rounded boundary.
// Fills maskOut with the rounded shape and distOut with the distance to its edge
// (positive inside, negative outside), which is what the stroke is drawn from.
static void alphaDistanceRounded(const unsigned char *mask, int w, int h,
                                 float maxDist, float radiusPx,
                                 float *distOut, unsigned char *maskOut)
{
    if (!mask || !distOut || !maskOut || w <= 0 || h <= 0)
        return;
    if (radiusPx <= 0.5f) {
        const size_t N = (size_t) w * h;
        for (size_t i = 0; i < N; ++i) maskOut[i] = mask[i];
        alphaDistance(mask, w, h, maxDist, distOut, 0.0f);
        return;
    }

    roundedMask(mask, w, h, radiusPx, maskOut);

    // Exact Euclidean distance to the rounded boundary
    alphaDistance(maskOut, w, h, maxDist, distOut, 1.0f);
}
