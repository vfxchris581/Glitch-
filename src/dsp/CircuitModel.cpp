#include "CircuitModel.h"
#include <algorithm>
#include <cmath>

namespace pllglitch
{
void CircuitModel::prepare (double internalRate, int perTick, double tolerance, uint32_t seed)
{
    samplesPerTick = perTick;
    fs = internalRate;
    input.prepare (fs, seed);
    pll.prepare (fs);
    behaviour.prepare (fs / samplesPerTick, tolerance);
    gateAttack = 1.0 - std::exp (-1.0 / (0.0007 * fs));
    reset();
}

void CircuitModel::reset()
{
    input.reset();
    pll.reset();
    behaviour.reset();
    carrierPhase = gate = 0.0;
    sinceEdge = 1.0;
    period = 0.0;
    sincePeriod = 1.0;
    ratio = 1.0;
    ratioStep = refPhase = 0.0;
    refActive = refHigh = false;
    open = clockHigh = clockToggle = false;
    tick (Params {});
}

void CircuitModel::tick (const Params& p, const LoopModulation& m)
{
    values = behaviour.tick (p, pll.errorActivity(), open);
    modulation = m;
    if (m.multiplier > 0) values.divider = std::clamp (m.multiplier, 1, 64);

    // Slide to the new ratio over one tick. Landing exactly on 1 lets the untouched path take over again.
    if (std::abs (m.pitchRatio - ratio) < 1.0e-9) { ratio = m.pitchRatio; ratioStep = 0.0; }
    else ratioStep = (m.pitchRatio - ratio) / samplesPerTick;

    const bool wanted = m.referenceAmount > 0.0 || ratio != 1.0 || ratioStep != 0.0;
    if (wanted && ! refActive)
    {
        refPhase = period > 0.0 ? std::min (0.999, sincePeriod / period) : 0.0;
        refHigh = input.isHigh();
    }
    refActive = wanted;
    input.update (values);
    pll.update (values);
    gateRelease = 1.0 - std::exp (-1.0 / (values.gateRelease * fs));
}

double CircuitModel::carrier (double external) noexcept
{
    if (values.carrierLevel <= 0.0) return 0.0;
    if (values.carrierExternal)
    {
        // The pedal's clock input reacts to leading edges; each one flips the carrier.
        const bool now = clockHigh ? external > 0.05 : external > 0.15;
        if (now && ! clockHigh) clockToggle = ! clockToggle;
        clockHigh = now;
        return clockToggle ? 1.0 : -1.0;
    }
    carrierPhase += values.carrierHz / fs;
    carrierPhase -= std::floor (carrierPhase);
    return carrierPhase < 0.5 ? 1.0 : -1.0;
}

// Stands in for the comparator's edges. It runs at the period the comparator last measured, so everything that upsets
// tracking (harmonics, Confusion, chords) still reaches the loop; the curves only move or replace that pitch.
Edge CircuitModel::reference (Edge guitar) noexcept
{
    ++sincePeriod;
    if (guitar.direction > 0)
    {
        const double measured = sincePeriod - 1.0 + guitar.time;
        // Out of 25 Hz .. 12 kHz it is a pause or a glitch in the comparator, not a pitch.
        if (measured > fs / 12000.0 && measured < fs / 25.0) period = measured;
        sincePeriod = 1.0 - guitar.time;
    }
    if (! refActive) return guitar;

    ratio += ratioStep;
    const double played = period > 0.0 ? fs / period : 110.0;
    const double a = modulation.referenceAmount;
    const double hz = (a <= 0.0 ? played : a >= 1.0 ? modulation.referenceHz : played * std::pow (modulation.referenceHz / played, a)) * ratio;
    const double step = std::clamp (hz / fs, 1.0e-7, 0.25);

    Edge e;
    const double next = refPhase + step;
    if (refPhase < 0.5 && next >= 0.5 && refHigh)  { e.direction = -1; e.time = (0.5 - refPhase) / step; refHigh = false; }
    else if (next >= 1.0)                          { e.direction = 1;  e.time = (1.0 - refPhase) / step; refHigh = true; }
    refPhase = next - std::floor (next);
    e.time = std::clamp (e.time, 0.0, 0.999999);
    return e;
}

CircuitModel::Output CircuitModel::process (double volts, double external) noexcept
{
    const bool wasHigh = refActive ? refHigh : input.isHigh();
    const Edge edge = input.process (volts, pll.dividedSquare(), carrier (external));

    const double env = input.envelope();
    sinceEdge = edge.direction > 0 ? 0.0 : sinceEdge + 1.0 / fs;

    // Pulses pass while the level is up and the comparator keeps firing. After 40 ms without an edge the note is
    // gone (or Confusion has lost it) and the loop is left to float at its last frequency.
    open = env > (open ? 0.5 * values.gateOpen : values.gateOpen) && sinceEdge < 0.04;
    gate += (open ? gateAttack : gateRelease) * ((open ? 1.0 : 0.0) - gate);

    const Edge loopEdge = reference (edge);
    pll.setPitchRatio (ratio);
    return { pll.process (loopEdge, wasHigh, open, env), gate };
}
} // namespace pllglitch
