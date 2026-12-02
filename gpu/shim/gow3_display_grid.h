// SPDX-License-Identifier: GPL-2.0-or-later
// gow3 display lock (research/docs/design-display-lock.md): the display's refresh grid fitted from vblank wake-up
// times. Ported from MGS2-Lab's Display Lock (MGSHDFix/src/features/mgs2_lab/lab_present_pacer.cpp, VBlankGrid).
//
// A thread wakes from IDXGIOutput::WaitForVBlank a variable time after each vblank, so single intervals are noisy
// (MGS2: 239.78-240.13 Hz read where PresentMon measured 240.005). Each timestamp gets its vblank number (a gap of
// k periods counts k: a late or missed wake-up does not bend the line), a least-squares line t = a + b n gives the
// period, and the line is moved down to the earliest wake-ups (the 5th percentile of the residuals), the closest
// to the vblanks themselves. Irregular intervals (variable refresh) give no grid.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace Gow3DisplayGrid {

struct Grid {
    bool ok = false;
    double period_ns = 0; ///< the fitted refresh period
    double last_ns = 0;   ///< the fitted time of the newest vblank (same clock as the samples)
    double spread_ns = 0; ///< 95th - 5th percentile of the residuals: the wake-up jitter
};

/// `t`: wake-up times in ns, oldest first. At least 64 are needed.
inline Grid Fit(const std::int64_t* t, std::size_t count) {
    Grid g;
    if (count < 64) {
        return g;
    }
    std::vector<double> d(count - 1);
    for (std::size_t i = 1; i < count; ++i) {
        d[i - 1] = static_cast<double>(t[i] - t[i - 1]);
    }
    std::vector<double> sorted = d;
    std::sort(sorted.begin(), sorted.end());
    const double rough = sorted[sorted.size() / 2];
    if (rough <= 0 || sorted[sorted.size() / 10] < rough * 0.5 || sorted[sorted.size() * 9 / 10] > rough * 1.5) {
        return g; // irregular: variable refresh, or not enough steady vblanks
    }
    std::vector<double> n(count), y(count);
    double k = 0;
    for (std::size_t i = 0; i < count; ++i) {
        if (i > 0) {
            k += std::max(1.0, std::round(d[i - 1] / rough));
        }
        n[i] = k;
        y[i] = static_cast<double>(t[i] - t[0]);
    }
    double sn = 0, sy = 0, snn = 0, sny = 0;
    const double m = static_cast<double>(count);
    for (std::size_t i = 0; i < count; ++i) {
        sn += n[i];
        sy += y[i];
        snn += n[i] * n[i];
        sny += n[i] * y[i];
    }
    const double den = m * snn - sn * sn;
    if (den <= 0) {
        return g;
    }
    const double b = (m * sny - sn * sy) / den;
    const double a = (sy - b * sn) / m;
    std::vector<double> res(count);
    for (std::size_t i = 0; i < count; ++i) {
        res[i] = y[i] - (a + b * n[i]);
    }
    std::sort(res.begin(), res.end());
    const double low = res[res.size() / 20];
    g.spread_ns = res[res.size() * 19 / 20] - low;
    g.period_ns = b;
    g.last_ns = static_cast<double>(t[0]) + a + b * n.back() + low;
    // A wide spread means the samples do not sit on one grid (a stall's gap that is not a whole number of
    // refreshes, display lock run 1's start-up: 59.85 Hz with a 3 ms spread): no grid rather than a bent one.
    g.ok = b > rough * 0.9 && b < rough * 1.1 && g.spread_ns < 0.15 * b;
    return g;
}

/// The first vblank of the grid at or after `x` (ns, the samples' clock).
inline double VblankAtOrAfter(const Grid& g, double x) {
    const double k = std::ceil((x - g.last_ns) / g.period_ns);
    return g.last_ns + k * g.period_ns;
}

} // namespace Gow3DisplayGrid
