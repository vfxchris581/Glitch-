// CD4046-class phase-locked loop used as a frequency multiplier: phase comparators 1 (XOR) and 2 (edge-triggered,
// three-state), passive lag-lead loop filter, linear VCO, and a 2^n counter in the feedback path.
//
// It is simulated event by event: every comparator, counter and VCO edge is placed inside the internal sample it
// falls in, so loop timing does not depend on the sample rate. Output edges are drawn with a band-limited step.
#pragma once
#include "CircuitValues.h"
#include "InputStage.h"

namespace pllglitch
{
class PhaseLockedLoop
{
public:
    static constexpr double vdd = 9.0;
    static constexpr double vth = 1.0;              // V, source-follower offset: below it the VCO idles at fmin
    static constexpr double fMinRef = 30.0;         // Hz, both referred to the input (VCO frequency / divider)
    static constexpr double fSpanRef = 2400.0;

    void prepare (double internalRate);
    void reset();
    void update (const CircuitValues&);

    // Returns the pulse output, +-1, one internal sample late. enabled = false puts the comparators in high-Z.
    double process (Edge input, bool inputHighBefore, bool enabled, double envelope) noexcept;

    // Two-point modulation: this scales the VCO while CircuitModel scales the reference by the same ratio, so the
    // loop stays locked and the pitch moves at once instead of at the loop's own speed. 1 = off.
    void setPitchRatio (double r) noexcept { ratio = r; }

    double dividedSquare() const noexcept { return count < v.divider / 2 ? 1.0 : -1.0; }
    double vcoHz() const noexcept { return freq; }
    double controlVolts() const noexcept { return vc; }
    double errorActivity() const noexcept { return activity; }      // 0 locked .. 1 slewing

private:
    double outputLevel (bool inHigh) const noexcept;
    void emit (double newLevel, double t) noexcept;

    double dt = 1.0 / 384000.0;
    CircuitValues v;
    double vc = 0.0, phase = 0.0, freq = 0.0;
    double errSmooth = 0.0, errCoef = 0.0;
    double activity = 0.0, activityCoef = 0.0;
    double leak = 1.0;
    double ratio = 1.0;
    int count = 0, pc2 = 0;
    double level = 1.0, prevSample = 0.0, prevCorr = 0.0, corr = 0.0;
};
} // namespace pllglitch
