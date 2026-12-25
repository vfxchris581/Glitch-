#include "GlitchBehaviour.h"
#include <algorithm>
#include <cmath>

namespace pllglitch
{
static double logBlend (double a, double b, double t) { return a * std::pow (b / a, t); }
static double ramp (double x, double from, double to)
{
    const double t = std::clamp ((x - from) / (to - from), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

void GlitchBehaviour::prepare (double controlRate, double tol)
{
    dt = 1.0 / controlRate;
    tolerance = tol;
    reset();
}

void GlitchBehaviour::reset()
{
    current = State::idle;
    timer = unlockedFor = 0.0;
    driftPhase = 0.0;
}

// Lock-Up: when the loop loses the note, its correction current is starved for a set time, so the VCO hangs where
// the error left it. The timer only ever starts from a real loss of lock.
void GlitchBehaviour::runLockUp (const Params& p, double activity, bool gateOpen)
{
    const bool unlocked = activity > 0.2;
    unlockedFor = unlocked ? unlockedFor + dt : 0.0;
    timer -= dt;

    switch (current)
    {
        case State::idle:
            if (p.lockUp > 0.02 && gateOpen && unlockedFor > 0.004)
            {
                current = State::held;
                timer = 0.015 + 2.2 * p.lockUp * p.lockUp * (0.4 + 0.6 * std::min (1.0, activity * 1.5));
            }
            break;

        case State::held:
            if (timer <= 0.0 || p.lockUp <= 0.02)
            {
                current = State::recovering;
                timer = 0.09 + 0.15 * p.lockUp;     // a new lock-up may start after this even without a lock
            }
            break;

        case State::recovering:
            if (activity < 0.08 || timer <= 0.0) { current = State::idle; unlockedFor = 0.0; }
            break;
    }
}

CircuitValues GlitchBehaviour::tick (const Params& p, double activity, bool gateOpen)
{
    runLockUp (p, activity, gateOpen);

    const double g = p.glitch, l = p.lockUp;
    const double c = std::pow (p.confusion, 1.5);       // pot taper: most of the travel is still playable
    CircuitValues v;

    // Confusion: the conditioning ahead of the comparator (levelling, filter, thresholds) is taken away. With the filter open and the thresholds
    // low, harmonics cross as well as the fundamental, so a bright bridge pickup confuses it sooner than a dark one.
    v.preGain = 40.0 * std::pow (10.0, (p.sensitivity - 0.5) * 2.0);
    v.headroom = logBlend (60.0, 4.0, std::pow (c, 0.7));
    v.conditionerHz = logBlend (600.0, 6500.0, c);
    v.peakRatio = 0.80 - 0.74 * std::pow (c, 0.8);
    v.peakDecay = logBlend (0.030, 0.004, c);
    v.pc1Weight = 0.75 * ramp (p.confusion, 0.5, 1.0);

    // Glitch: comparator error leaks into the VCO pin, the damping resistor goes and the loop speeds up. The loop
    // capacitor also leaks, so the comparator has to top it up every cycle: even a held note then carries an error
    // pulse per cycle for the ripple to act on.
    v.leakage = 0.30 * std::pow (g, 1.3);
    v.ripple = 4.5 * g * g * (1.0 + 0.4 * c);
    v.crosstalk = (0.12 * g * g + 0.10 * c * g) * (0.6 + 1.14 * p.instability);
    v.errorShape = ramp (g, 0.25, 0.85);

    const double speed = std::pow (10.0, (p.tracking - 0.5) * 1.2);
    v.tau1 = 0.80 / (speed * speed) / (1.0 + 2.5 * g) * (1.0 + 7.0 * l * l);

    // A comparator that never lets go means the loop is slewing to a new note: switch in a faster charging path.
    v.tau1 /= 1.0 + 6.0 * ramp (activity, 0.45, 0.85);
    v.tau2 = 0.030 / speed * (1.0 - 0.85 * g) * (1.0 + 1.5 * l * l);
    v.tau1 *= 1.0 + tolerance;
    v.tau2 = std::min (v.tau2 * (1.0 - tolerance), 0.5 * v.tau1);

    // Lock-Up
    if (current == State::held) v.drive = 1.0 - 0.995 * std::pow (std::min (1.0, l * 1.4), 0.35);
    v.gateRelease = 0.006 + 1.3 * l * l;

    // Instability: slow thermal drift and supply sag. A locked loop corrects both; an unlocked one does not.
    driftPhase += dt * 0.13;
    if (driftPhase >= 1.0) driftPhase -= 1.0;
    const double w = 2.0 * 3.14159265358979323846 * driftPhase;
    v.ripple *= 1.0 + 1.5 * tolerance;
    v.conditionerHz *= 1.0 + tolerance;
    v.peakRatio *= 1.0 - tolerance;
    v.vcoTrim = 1.0 + 0.4 * tolerance + 0.012 * p.instability * (std::sin (w) + 0.5 * std::sin (3.0 * w + 1.0));
    v.sag = 0.030 * p.instability * (1.0 + g);

    v.noiseVolts = 0.0002 + 0.05 * p.noise * p.noise * (1.0 + 2.0 * c);

    v.divider = 1 << octavesFor (p.frequency);
    if (usesCarrier (p.frequency))
    {
        // The carrier rides on the comparator threshold, so edges come from the beat between it and the string.
        v.carrierLevel = 0.75;
        v.carrierHz = p.carrierHz * (1.0 + tolerance);
        v.carrierExternal = p.carrierSource == CarrierSource::sidechain;
    }
    return v;
}
} // namespace pllglitch
