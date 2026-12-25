// Frequency tracking front end: coupling cap, high-gain preamp that clips on the 9 V supply, conditioning
// low-pass and a comparator whose thresholds ride on the signal's own peaks. All tracking errors start here,
// from the harmonics, level and decay of what is played. Nothing is triggered at random.
#pragma once
#include "CircuitValues.h"
#include <cstdint>

namespace pllglitch
{
struct Edge
{
    int direction = 0;      // +1 rising, -1 falling, 0 none
    double time = 0.0;      // 0..1 within the current internal sample
};

class InputStage
{
public:
    void prepare (double internalRate, uint32_t noiseSeed);
    void reset();
    void update (const CircuitValues&);

    // volts: guitar at the jack. divided: the loop's divider output, +-1. carrier: +-1.
    Edge process (double volts, double divided, double carrier) noexcept;

    double envelope() const noexcept { return env; }    // V at the preamp output
    bool isHigh() const noexcept { return high; }

private:
    double noise() noexcept;

    double fs = 384000.0;
    CircuitValues v;
    uint32_t seed0 = 1, seed = 1;
    double hpCoef = 0.0, hpX = 0.0, hpY = 0.0;
    double couplingCoef = 0.0, couplingX = 0.0, couplingY = 0.0;
    double b0 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    double posPeak = 0.0, negPeak = 0.0, decay = 0.0;
    double env = 0.0, envDecay = 0.0, envAttack = 0.0;
    double last = 0.0;
    double noiseScale = 0.0;
    bool high = false;
};
} // namespace pllglitch
