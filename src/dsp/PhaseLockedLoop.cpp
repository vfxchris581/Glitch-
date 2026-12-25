#include "PhaseLockedLoop.h"
#include <algorithm>
#include <cmath>

namespace pllglitch
{
void PhaseLockedLoop::prepare (double internalRate)
{
    dt = 1.0 / internalRate;
    errCoef = 1.0 - std::exp (-dt / 0.0003);        // stray RC between the comparator output and the VCO pin
    activityCoef = 1.0 - std::exp (-dt / 0.012);
    leak = std::exp (-dt / 20.0);                   // loop capacitor leakage
    reset();
}

void PhaseLockedLoop::reset()
{
    vc = vth + (vdd - vth) * (110.0 - fMinRef) / fSpanRef;   // charged to an open A string
    phase = errSmooth = activity = freq = 0.0;
    count = pc2 = 0;
    ratio = 1.0;
    level = 1.0;
    prevSample = prevCorr = corr = 0.0;
}

void PhaseLockedLoop::update (const CircuitValues& nv)
{
    v = nv;
    if (count >= v.divider) count %= v.divider;
}

double PhaseLockedLoop::outputLevel (bool inHigh) const noexcept
{
    const bool vco = phase < 0.5;
    const bool error = pc2 != 0 || (v.pc1Weight > 0.3 && inHigh != (count < v.divider / 2));
    return (vco ? 1.0 : -1.0) * (error ? 1.0 - 2.0 * v.errorShape : 1.0);
}

// Step of the output at time t inside this sample, smoothed by a triangular kernel two samples wide.
void PhaseLockedLoop::emit (double newLevel, double t) noexcept
{
    const double h = newLevel - level;
    prevCorr += h * 0.5 * (1.0 - t) * (1.0 - t);
    corr     -= h * 0.5 * t * t;
    level = newLevel;
}

double PhaseLockedLoop::process (Edge input, bool inHigh, bool enabled, double envelope) noexcept
{
    const double g2 = (1.0 - v.pc1Weight) * v.drive;
    const double g1 = v.pc1Weight * v.drive;
    const double kick = v.tau2 / v.tau1;
    const double supply = 1.0 - v.sag * envelope;
    bool edgePending = input.direction != 0;
    double t = 0.0, active = 0.0;

    // Bounded: the VCO cannot reach one edge per internal sample, so four segments are already generous.
    for (int guard = 0; guard < 8; ++guard)
    {
        double current = enabled ? -v.leakage * v.drive * vc : 0.0, error = 0.0;
        if (enabled)
        {
            if (pc2 != 0) { current += g2 * ((pc2 > 0 ? vdd : 0.0) - vc); error += pc2 * (1.0 - v.pc1Weight); }
            if (v.pc1Weight > 0.0)
            {
                const bool x = inHigh != (count < v.divider / 2);
                current += g1 * ((x ? vdd : 0.0) - vc);
                error += (x ? 1.0 : -1.0) * v.pc1Weight;
            }
        }

        const double pin = std::clamp (vc + current * kick + v.ripple * errSmooth, 0.0, vdd * supply);
        const double refHz = (fMinRef + fSpanRef * std::max (0.0, pin - vth) / (vdd - vth)) * supply * v.vcoTrim;
        freq = ratio == 1.0 ? refHz * v.divider : std::min (refHz * v.divider * ratio, 0.45 / dt);

        const double step = freq * dt;                              // cycles per internal sample
        const double toVcoEdge = ((phase < 0.5 ? 0.5 : 1.0) - phase) / step;
        double next = 1.0;
        int event = 0;
        if (edgePending && input.time <= next)      { next = std::max (input.time, t); event = 1; }
        if (t + toVcoEdge < next)                   { next = t + toVcoEdge; event = 2; }

        const double len = next - t;
        vc = std::clamp (vc + current * len * dt / v.tau1, 0.0, vdd);
        errSmooth += (error - errSmooth) * errCoef * len;
        active += pc2 != 0 ? len : 0.0;
        t = next;

        if (event == 0) { phase += len * step; break; }

        if (event == 1)
        {
            phase += len * step;
            edgePending = false;
            inHigh = input.direction > 0;
            if (inHigh && enabled) pc2 = std::min (1, pc2 + 1);
        }
        else if (phase < 0.5) phase = 0.5;
        else
        {
            phase = 0.0;
            if (++count >= v.divider)
            {
                count = 0;
                if (enabled) pc2 = std::max (-1, pc2 - 1);
            }
        }
        const double nl = outputLevel (inHigh);
        if (nl != level) emit (nl, t);
    }

    if (! enabled) { pc2 = 0; active = 0.0; }
    vc *= leak;
    activity += activityCoef * (active - activity);

    const double out = prevSample + prevCorr;
    prevSample = level;
    prevCorr = corr;
    corr = 0.0;
    return out;
}
} // namespace pllglitch
