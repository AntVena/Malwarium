// price_curve.h: how a price climbs with what has been bought already. The Rig Shop's rows, a
// pet's defrags and the sale of a Daemon all go through it.
#pragma once

#include <algorithm>
#include <cstdint>

#include "tunables.h"

namespace mal {

// 0 for anything under 1.
constexpr int floorLog2(int m) {
    int e = 0;
    while ((m >>= 1) > 0) ++e;
    return e;
}

// The price after n purchases.
enum class RigCostCurve : uint8_t {
    kFixed,       // start
    kLinear,      // start + step * n
    kDoubling,    // start * 2^n
    kHalving,     // start / 2^n, at least 1
    kLogStep,     // start * 2^floor(log2(n)): doubles as n passes each power of two
    kLogStepHalf, // start * 2^(floor(log2(n + 1)) - 1): the same, a step lower
};

constexpr int rigUpgradeCost(int start, int n, RigCostCurve curve, int step = 0) {
    if (n < 0) n = 0;
    switch (curve) {
        case RigCostCurve::kFixed:
            return start;
        case RigCostCurve::kLinear:
            return start + step * n;
        case RigCostCurve::kDoubling:
            return start << n;
        case RigCostCurve::kHalving:
            return std::max(1, start >> n);
        case RigCostCurve::kLogStep:
            return start << floorLog2(n);
        case RigCostCurve::kLogStepHalf: {
            const int e = floorLog2(n + 1) - 1;
            return e >= 0 ? (start << e) : std::max(1, start >> -e);
        }
    }
    return start;
}

// What SELL pays for a Daemon: flat up to the par level, so none is worth less than the sticker,
// then on kLogStep over the levels past it.
constexpr int daemonSaleBits(int level) {
    return rigUpgradeCost(kDaemonSaleBits, level - kDaemonSaleParLevel, RigCostCurve::kLogStep);
}

}  // namespace mal
