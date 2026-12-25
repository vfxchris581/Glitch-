// Settings and input for the 0.9 regression reference in tests/data/reference-0.9.i16.
#pragma once
#include "TestSupport.h"

namespace test
{
constexpr int referenceSamples = 24000;     // per case, 48 kHz mono

inline std::vector<float> referenceInput()
{
    // Built from exact phases rather than decays through libm, so every platform feeds the engine the same signal.
    std::vector<float> x (referenceSamples);
    for (int n = 0; n < referenceSamples; ++n)
    {
        const double t = n / 48000.0, f = n < 12000 ? 110.0 : 146.83, a = 0.3 * (1.0 - 0.9 * (n % 12000) / 12000.0);
        x[static_cast<size_t> (n)] = static_cast<float> (a * (std::sin (2 * pi * f * t) + 0.5 * std::sin (4 * pi * f * t + 0.6) + 0.2 * std::sin (6 * pi * f * t + 1.1)));
    }
    return x;
}

inline std::vector<pllglitch::Params> referenceCases()
{
    std::vector<pllglitch::Params> c (4);
    c[1].frequency = pllglitch::Frequency::oct3;
    c[1].glitch = 0.25;
    c[2].routing = pllglitch::Routing::vca;
    c[2].lockUp = 0.4;
    c[3].originalMode = false;
    c[3].mix = 0.7;
    c[3].shape = -0.4;
    c[3].dynamics = 0.5;
    c[3].tracking = 0.6;
    return c;
}
} // namespace test
