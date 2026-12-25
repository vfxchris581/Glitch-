#include "InputStage.h"
#include <algorithm>
#include <cmath>

namespace pllglitch
{
static constexpr double pi = 3.14159265358979323846;
static constexpr double rail = 4.0;     // V either side of the bias point on a 9 V supply

void InputStage::prepare (double internalRate, uint32_t noiseSeed)
{
    fs = internalRate;
    seed0 = noiseSeed;
    hpCoef = std::exp (-2.0 * pi * 25.0 / fs);
    couplingCoef = std::exp (-2.0 * pi * 15.0 / fs);
    envAttack = 1.0 - std::exp (-1.0 / (0.0004 * fs));
    envDecay = std::exp (-1.0 / (0.05 * fs));
    reset();
}

void InputStage::reset()
{
    seed = seed0;
    hpX = hpY = couplingX = couplingY = z1 = z2 = posPeak = negPeak = env = last = 0.0;
    high = false;
}

void InputStage::update (const CircuitValues& nv)
{
    v = nv;
    const double w = std::tan (pi * std::min (v.conditionerHz, 0.45 * fs) / fs);
    const double n = 1.0 / (1.0 + std::sqrt (2.0) * w + w * w);
    b0 = w * w * n;
    a1 = 2.0 * (w * w - 1.0) * n;
    a2 = (1.0 - std::sqrt (2.0) * w + w * w) * n;
    decay = std::exp (-1.0 / (v.peakDecay * fs));
    // Keep the noise density constant whatever the internal rate is.
    noiseScale = v.noiseVolts * std::sqrt (fs / 384000.0) * std::sqrt (3.0);
}

double InputStage::noise() noexcept
{
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return static_cast<double> (static_cast<int32_t> (seed)) / 2147483648.0;
}

Edge InputStage::process (double volts, double divided, double carrier) noexcept
{
    hpY = hpCoef * (hpY + volts - hpX);
    hpX = volts;

    const double amplified = v.preGain * hpY;
    const double level = std::min (std::abs (amplified), 2.0 * rail);
    if (level > env) env += envAttack * (level - env);
    else             env = std::max (level, env * envDecay);

    // Slightly asymmetric clipping: a single-supply stage never sits exactly mid-rail.
    const double u = amplified / v.headroom + 0.08;
    const double shaped = v.headroom * (u / std::sqrt (1.0 + u * u) - 0.0797);

    // Coupling cap into the comparator. Without it the clipper's offset buries high notes under the low-pass.
    const double clipped = couplingCoef * (couplingY + shaped - couplingX);
    couplingX = shaped;
    couplingY = clipped;

    const double y0 = b0 * clipped + z1;
    z1 = 2.0 * b0 * clipped - a1 * y0 + z2;
    z2 = b0 * clipped - a2 * y0;

    const double peak = std::max (posPeak, negPeak);
    const double y = y0 + noiseScale * noise() + peak * (v.crosstalk * divided + v.carrierLevel * carrier);

    posPeak = std::max (y0, posPeak * decay);
    negPeak = std::max (-y0, negPeak * decay);

    Edge e;
    const double threshold = high ? -std::max (negPeak * v.peakRatio, v.minHysteresis)
                                  :  std::max (posPeak * v.peakRatio, v.minHysteresis);
    if (high ? y < threshold : y > threshold)
    {
        high = ! high;
        e.direction = high ? 1 : -1;
        const double d = y - last;
        e.time = d != 0.0 ? std::clamp ((threshold - last) / d, 0.0, 0.999999) : 0.0;
    }
    last = y;
    return e;
}
} // namespace pllglitch
