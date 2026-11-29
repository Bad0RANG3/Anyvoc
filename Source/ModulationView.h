#pragma once
#include "ModulationRoute.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace anyvoc
{
inline float applyModulationExcursion (int destination, float base, float offset)
{
    if (destination == 1 || destination == 8) return base * std::exp2 (5.0f * offset);
    if (destination >= 42 && destination <= 44) return base + offset * 50.0f;
    if (destination >= 45 && destination <= 47) return base + offset * 100.0f;
    if (destination >= 48 && destination <= 50) return base + offset * 0.49f;
    if (destination >= 51 && destination <= 53) return base + offset * 78.0f;
    if (destination == 64) return base + offset * 1.47f;
    if (destination == 65) return base + offset * 0.85f;
    return base + offset;
}

// Nominal excursion of ONE route. UI clips this to the base control's range.
// This is not voice telemetry: other routes, envelopes, tracking and sample-rate
// limits are intentionally absent. LFOs are bipolar; all other sources unipolar.
inline std::pair<float, float> modulationRange (int destination, float base, int source, float amount)
{
    if (source <= 0 || source >= static_cast<int> (modulationSourceCount)) return { base, base };
    const float a = isNaturalBipolarSource (source) ? -amount : 0.0f;
    const float b = amount;
    const float first = applyModulationExcursion (destination, base, a);
    const float second = applyModulationExcursion (destination, base, b);
    return { std::min (first, second), std::max (first, second) };
}

// The product of both source intervals is nominal, not live telemetry. Curves
// are monotonic and retain endpoints, so they do not alter the excursion ring.
inline std::pair<float, float> modulationRange (int destination, float base, const ModRoute& settings)
{
    const auto route = sanitiseModRoute (settings);
    if (! route.enabled || route.source == 0 || destination <= 0 || destination >= static_cast<int> (modulationDestinationCount))
        return { base, base };
    const auto primary = modulationSourceRange (route.source, route.polarity);
    const auto auxiliary = route.auxSource == 0 ? std::pair<float, float> { 1.0f, 1.0f }
                                              : modulationSourceRange (route.auxSource, route.auxPolarity);
    const float products[] { primary.first * auxiliary.first, primary.first * auxiliary.second,
                             primary.second * auxiliary.first, primary.second * auxiliary.second };
    const auto extrema = std::minmax_element (std::begin (products), std::end (products));
    const float first = applyModulationExcursion (destination, base, *extrema.first * route.amount);
    const float second = applyModulationExcursion (destination, base, *extrema.second * route.amount);
    return { std::min (first, second), std::max (first, second) };
}

inline std::pair<float, float> modulationRange (float base, const ModRoute& route)
{
    return modulationRange (route.destination, base, route);
}
}
