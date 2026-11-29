#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace anyvoc
{
inline bool isChaosLfoShape (int shape) noexcept { return shape == 6 || shape == 7; }

// A continuous ODE trajectory, never a repeated wavetable. The numerical grid
// is 128 RK4 steps per nominal LFO period, independent of audio sample rate.
// Cubic Hermite interpolation uses the ODE derivatives at both grid endpoints.
class ChaosLfoState
{
public:
    using Point = std::array<double, 3>;
    static constexpr int stepsPerPeriod = 128;

    void reset (int effectiveShape, int zeroBasedLfo) noexcept
    {
        shape = isChaosLfoShape (effectiveShape) ? effectiveShape : 0;
        index = std::clamp (zeroBasedLfo, 0, 9);
        fraction = 0.0;
        firstPeriodSteps = 0;
        recoveries = 0;
        if (shape == 0) { lower = upper = lowerSlope = upperSlope = {}; return; }
        initialiseSegment();
    }

    int getShape() const noexcept { return shape; }
    uint32_t getRecoveryCount() const noexcept { return recoveries; }
    double getNominalProgress() const noexcept
    { return std::min (1.0, (static_cast<double> (firstPeriodSteps) + fraction) / stepsPerPeriod); }

    Point rawPoint() const noexcept
    {
        if (fraction == 0.0) return lower;
        const double t = fraction, t2 = t * t, t3 = t2 * t;
        const double a = 2 * t3 - 3 * t2 + 1, b = t3 - 2 * t2 + t;
        const double c = -2 * t3 + 3 * t2, d = t3 - t2;
        Point result {};
        for (size_t axis = 0; axis < 3; ++axis)
            result[axis] = a * lower[axis] + b * stepSize() * lowerSlope[axis]
                         + c * upper[axis] + d * stepSize() * upperSlope[axis];
        return result;
    }

    float pointX() const noexcept
    {
        if (shape == 0) return 0.0f;
        double x = lower[0];
        if (fraction != 0.0)
        {
            const double h = stepSize();
            const double t = fraction, t2 = t * t, t3 = t2 * t;
            const double a = 2 * t3 - 3 * t2 + 1, b = t3 - 2 * t2 + t;
            const double c = -2 * t3 + 3 * t2, d = t3 - t2;
            x = a * lower[0] + b * h * lowerSlope[0]
              + c * upper[0] + d * h * upperSlope[0];
        }
        return softsign (x, shape == 6 ? 10.0 : 6.0);
    }

    std::array<float, 3> point() const noexcept
    {
        if (shape == 0) return {};
        auto p = rawPoint();
        const double xy = shape == 6 ? 10.0 : 6.0;
        const double z = shape == 6 ? 25.0 : 10.0;
        p[2] -= z;
        return { softsign (p[0], xy), softsign (p[1], xy), softsign (p[2], z) };
    }

    void advance (double nominalCycles, bool oneShot = false) noexcept
    {
        if (shape == 0 || ! std::isfinite (nominalCycles) || nominalCycles <= 0.0) return;
        // All engine rates have delta < 1 (sample rate > 1000 Hz, rate <= 1000).
        // Cap malformed direct callers too: at most 128 numerical steps/call.
        double steps = std::min (1.0, nominalCycles) * stepsPerPeriod;
        if (oneShot)
        {
            const double remaining = stepsPerPeriod - static_cast<double> (firstPeriodSteps) - fraction;
            if (remaining <= 0.0) return;
            if (steps >= remaining - 1.0e-11)
            {
                if (shape == 6)
                    while (firstPeriodSteps < stepsPerPeriod) advanceSegmentLorenz();
                else
                    while (firstPeriodSteps < stepsPerPeriod) advanceSegmentRossler();
                fraction = 0.0;
                return;
            }
        }
        fraction += steps;
        if (fraction >= 1.0)
        {
            if (shape == 6) advanceMultipleLorenz();
            else advanceMultipleRossler();
        }
    }

private:
    double stepSize() const noexcept { return (shape == 6 ? 1.0 : 6.0) / stepsPerPeriod; }
    Point derivative (const Point& p) const noexcept
    {
        if (shape == 6)
            return { 10.0 * (p[1] - p[0]), p[0] * (28.0 - p[2]) - p[1],
                     p[0] * p[1] - (8.0 / 3.0) * p[2] };
        return { -p[1] - p[2], p[0] + .2 * p[1], .2 + p[2] * (p[0] - 5.7) };
    }
    Point rk4 (const Point& p, const Point& k1) const noexcept
    {
        const double h = stepSize();
        Point temporary {};
        for (size_t axis = 0; axis < 3; ++axis) temporary[axis] = p[axis] + .5 * h * k1[axis];
        const auto k2 = derivative (temporary);
        for (size_t axis = 0; axis < 3; ++axis) temporary[axis] = p[axis] + .5 * h * k2[axis];
        const auto k3 = derivative (temporary);
        for (size_t axis = 0; axis < 3; ++axis) temporary[axis] = p[axis] + h * k3[axis];
        const auto k4 = derivative (temporary);
        for (size_t axis = 0; axis < 3; ++axis)
            temporary[axis] = p[axis] + (h / 6.0) * (k1[axis] + 2 * k2[axis] + 2 * k3[axis] + k4[axis]);
        return temporary;
    }
    void initialiseSegment() noexcept
    {
        lower = { 1.0 + .01 * index, shape == 6 ? 1.0 : 0.0, shape == 6 ? 1.0 : 0.0 };
        lowerSlope = derivative (lower);
        upper = rk4 (lower, lowerSlope);
        upperSlope = derivative (upper);
    }
    void advanceMultipleLorenz() noexcept
    {
        constexpr double h = 1.0 / stepsPerPeriod;
        constexpr double halfH = .5 * h;
        constexpr double sixthH = h / 6.0;
        constexpr double beta = 8.0 / 3.0;
        double u0 = upper[0], u1 = upper[1], u2 = upper[2];
        double us0 = upperSlope[0], us1 = upperSlope[1], us2 = upperSlope[2];
        double l0 = lower[0], l1 = lower[1], l2 = lower[2];
        double ls0 = lowerSlope[0], ls1 = lowerSlope[1], ls2 = lowerSlope[2];
        double frac = fraction;
        int stepsDone = firstPeriodSteps;
        while (frac >= 1.0)
        {
            frac -= 1.0;
            l0 = u0; l1 = u1; l2 = u2;
            ls0 = us0; ls1 = us1; ls2 = us2;
            const double t2_0 = l0 + halfH * ls0, t2_1 = l1 + halfH * ls1, t2_2 = l2 + halfH * ls2;
            const double k2_0 = 10.0 * (t2_1 - t2_0), k2_1 = t2_0 * (28.0 - t2_2) - t2_1, k2_2 = t2_0 * t2_1 - beta * t2_2;
            const double t3_0 = l0 + halfH * k2_0, t3_1 = l1 + halfH * k2_1, t3_2 = l2 + halfH * k2_2;
            const double k3_0 = 10.0 * (t3_1 - t3_0), k3_1 = t3_0 * (28.0 - t3_2) - t3_1, k3_2 = t3_0 * t3_1 - beta * t3_2;
            const double t4_0 = l0 + h * k3_0, t4_1 = l1 + h * k3_1, t4_2 = l2 + h * k3_2;
            const double k4_0 = 10.0 * (t4_1 - t4_0), k4_1 = t4_0 * (28.0 - t4_2) - t4_1, k4_2 = t4_0 * t4_1 - beta * t4_2;
            u0 = l0 + sixthH * (ls0 + 2 * k2_0 + 2 * k3_0 + k4_0);
            u1 = l1 + sixthH * (ls1 + 2 * k2_1 + 2 * k3_1 + k4_1);
            u2 = l2 + sixthH * (ls2 + 2 * k2_2 + 2 * k3_2 + k4_2);
            if (! (std::abs (u0) <= 1.0e6 && std::abs (u1) <= 1.0e6 && std::abs (u2) <= 1.0e6))
            {
                if (recoveries != UINT32_MAX) ++recoveries;
                initialiseSegment();
                u0 = upper[0]; u1 = upper[1]; u2 = upper[2];
                us0 = upperSlope[0]; us1 = upperSlope[1]; us2 = upperSlope[2];
                l0 = lower[0]; l1 = lower[1]; l2 = lower[2];
                ls0 = lowerSlope[0]; ls1 = lowerSlope[1]; ls2 = lowerSlope[2];
            }
            else
            {
                us0 = 10.0 * (u1 - u0); us1 = u0 * (28.0 - u2) - u1; us2 = u0 * u1 - beta * u2;
            }
            if (stepsDone < stepsPerPeriod) ++stepsDone;
        }
        fraction = frac;
        firstPeriodSteps = stepsDone;
        lower = { l0, l1, l2 }; lowerSlope = { ls0, ls1, ls2 };
        upper = { u0, u1, u2 }; upperSlope = { us0, us1, us2 };
    }
    void advanceMultipleRossler() noexcept
    {
        constexpr double h = 6.0 / stepsPerPeriod;
        constexpr double halfH = .5 * h;
        constexpr double sixthH = h / 6.0;
        double u0 = upper[0], u1 = upper[1], u2 = upper[2];
        double us0 = upperSlope[0], us1 = upperSlope[1], us2 = upperSlope[2];
        double l0 = lower[0], l1 = lower[1], l2 = lower[2];
        double ls0 = lowerSlope[0], ls1 = lowerSlope[1], ls2 = lowerSlope[2];
        double frac = fraction;
        int stepsDone = firstPeriodSteps;
        while (frac >= 1.0)
        {
            frac -= 1.0;
            l0 = u0; l1 = u1; l2 = u2;
            ls0 = us0; ls1 = us1; ls2 = us2;
            const double t2_0 = l0 + halfH * ls0, t2_1 = l1 + halfH * ls1, t2_2 = l2 + halfH * ls2;
            const double k2_0 = -t2_1 - t2_2, k2_1 = t2_0 + .2 * t2_1, k2_2 = .2 + t2_2 * (t2_0 - 5.7);
            const double t3_0 = l0 + halfH * k2_0, t3_1 = l1 + halfH * k2_1, t3_2 = l2 + halfH * k2_2;
            const double k3_0 = -t3_1 - t3_2, k3_1 = t3_0 + .2 * t3_1, k3_2 = .2 + t3_2 * (t3_0 - 5.7);
            const double t4_0 = l0 + h * k3_0, t4_1 = l1 + h * k3_1, t4_2 = l2 + h * k3_2;
            const double k4_0 = -t4_1 - t4_2, k4_1 = t4_0 + .2 * t4_1, k4_2 = .2 + t4_2 * (t4_0 - 5.7);
            u0 = l0 + sixthH * (ls0 + 2 * k2_0 + 2 * k3_0 + k4_0);
            u1 = l1 + sixthH * (ls1 + 2 * k2_1 + 2 * k3_1 + k4_1);
            u2 = l2 + sixthH * (ls2 + 2 * k2_2 + 2 * k3_2 + k4_2);
            if (! (std::abs (u0) <= 1.0e6 && std::abs (u1) <= 1.0e6 && std::abs (u2) <= 1.0e6))
            {
                if (recoveries != UINT32_MAX) ++recoveries;
                initialiseSegment();
                u0 = upper[0]; u1 = upper[1]; u2 = upper[2];
                us0 = upperSlope[0]; us1 = upperSlope[1]; us2 = upperSlope[2];
                l0 = lower[0]; l1 = lower[1]; l2 = lower[2];
                ls0 = lowerSlope[0]; ls1 = lowerSlope[1]; ls2 = lowerSlope[2];
            }
            else
            {
                us0 = -u1 - u2; us1 = u0 + .2 * u1; us2 = .2 + u2 * (u0 - 5.7);
            }
            if (stepsDone < stepsPerPeriod) ++stepsDone;
        }
        fraction = frac;
        firstPeriodSteps = stepsDone;
        lower = { l0, l1, l2 }; lowerSlope = { ls0, ls1, ls2 };
        upper = { u0, u1, u2 }; upperSlope = { us0, us1, us2 };
    }
    void advanceSegmentLorenz() noexcept
    {
        constexpr double h = 1.0 / stepsPerPeriod;
        constexpr double halfH = .5 * h;
        constexpr double sixthH = h / 6.0;
        constexpr double beta = 8.0 / 3.0;
        const double p0 = upper[0], p1 = upper[1], p2 = upper[2];
        const double k1_0 = upperSlope[0], k1_1 = upperSlope[1], k1_2 = upperSlope[2];
        lower = { p0, p1, p2 };
        lowerSlope = { k1_0, k1_1, k1_2 };

        const double t2_0 = p0 + halfH * k1_0, t2_1 = p1 + halfH * k1_1, t2_2 = p2 + halfH * k1_2;
        const double k2_0 = 10.0 * (t2_1 - t2_0), k2_1 = t2_0 * (28.0 - t2_2) - t2_1, k2_2 = t2_0 * t2_1 - beta * t2_2;

        const double t3_0 = p0 + halfH * k2_0, t3_1 = p1 + halfH * k2_1, t3_2 = p2 + halfH * k2_2;
        const double k3_0 = 10.0 * (t3_1 - t3_0), k3_1 = t3_0 * (28.0 - t3_2) - t3_1, k3_2 = t3_0 * t3_1 - beta * t3_2;

        const double t4_0 = p0 + h * k3_0, t4_1 = p1 + h * k3_1, t4_2 = p2 + h * k3_2;
        const double k4_0 = 10.0 * (t4_1 - t4_0), k4_1 = t4_0 * (28.0 - t4_2) - t4_1, k4_2 = t4_0 * t4_1 - beta * t4_2;

        const double u0 = p0 + sixthH * (k1_0 + 2 * k2_0 + 2 * k3_0 + k4_0);
        const double u1 = p1 + sixthH * (k1_1 + 2 * k2_1 + 2 * k3_1 + k4_1);
        const double u2 = p2 + sixthH * (k1_2 + 2 * k2_2 + 2 * k3_2 + k4_2);
        const bool valid = std::isfinite (u0) && std::abs (u0) <= 1.0e6
                        && std::isfinite (u1) && std::abs (u1) <= 1.0e6
                        && std::isfinite (u2) && std::abs (u2) <= 1.0e6;
        if (! valid)
        {
            if (recoveries != UINT32_MAX) ++recoveries;
            initialiseSegment();
        }
        else
        {
            upper = { u0, u1, u2 };
            upperSlope = { 10.0 * (u1 - u0), u0 * (28.0 - u2) - u1, u0 * u1 - beta * u2 };
        }
        firstPeriodSteps = std::min (stepsPerPeriod, firstPeriodSteps + 1);
    }
    void advanceSegmentRossler() noexcept
    {
        constexpr double h = 6.0 / stepsPerPeriod;
        constexpr double halfH = .5 * h;
        constexpr double sixthH = h / 6.0;
        const double p0 = upper[0], p1 = upper[1], p2 = upper[2];
        const double k1_0 = upperSlope[0], k1_1 = upperSlope[1], k1_2 = upperSlope[2];
        lower = { p0, p1, p2 };
        lowerSlope = { k1_0, k1_1, k1_2 };

        const double t2_0 = p0 + halfH * k1_0, t2_1 = p1 + halfH * k1_1, t2_2 = p2 + halfH * k1_2;
        const double k2_0 = -t2_1 - t2_2, k2_1 = t2_0 + .2 * t2_1, k2_2 = .2 + t2_2 * (t2_0 - 5.7);

        const double t3_0 = p0 + halfH * k2_0, t3_1 = p1 + halfH * k2_1, t3_2 = p2 + halfH * k2_2;
        const double k3_0 = -t3_1 - t3_2, k3_1 = t3_0 + .2 * t3_1, k3_2 = .2 + t3_2 * (t3_0 - 5.7);

        const double t4_0 = p0 + h * k3_0, t4_1 = p1 + h * k3_1, t4_2 = p2 + h * k3_2;
        const double k4_0 = -t4_1 - t4_2, k4_1 = t4_0 + .2 * t4_1, k4_2 = .2 + t4_2 * (t4_0 - 5.7);

        const double u0 = p0 + sixthH * (k1_0 + 2 * k2_0 + 2 * k3_0 + k4_0);
        const double u1 = p1 + sixthH * (k1_1 + 2 * k2_1 + 2 * k3_1 + k4_1);
        const double u2 = p2 + sixthH * (k1_2 + 2 * k2_2 + 2 * k3_2 + k4_2);
        const bool valid = std::isfinite (u0) && std::abs (u0) <= 1.0e6
                        && std::isfinite (u1) && std::abs (u1) <= 1.0e6
                        && std::isfinite (u2) && std::abs (u2) <= 1.0e6;
        if (! valid)
        {
            if (recoveries != UINT32_MAX) ++recoveries;
            initialiseSegment();
        }
        else
        {
            upper = { u0, u1, u2 };
            upperSlope = { -u1 - u2, u0 + .2 * u1, .2 + u2 * (u0 - 5.7) };
        }
        firstPeriodSteps = std::min (stepsPerPeriod, firstPeriodSteps + 1);
    }
    static float softsign (double value, double scale) noexcept
    { return std::isfinite (value) ? static_cast<float> (value / (scale + std::abs (value))) : 0.0f; }

    int shape = 0, index = 0, firstPeriodSteps = 0;
    uint32_t recoveries = 0;
    double fraction = 0.0;
    Point lower {}, upper {}, lowerSlope {}, upperSlope {};
};
}
