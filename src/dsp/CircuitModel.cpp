#include "CircuitModel.h"
#include <cmath>

namespace pllglitch
{
void CircuitModel::prepare (double internalRate, int samplesPerTick, double tolerance, uint32_t seed)
{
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
    open = clockHigh = clockToggle = false;
    tick (Params {});
}

void CircuitModel::tick (const Params& p)
{
    values = behaviour.tick (p, pll.errorActivity(), open);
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

CircuitModel::Output CircuitModel::process (double volts, double external) noexcept
{
    const bool wasHigh = input.isHigh();
    const Edge edge = input.process (volts, pll.dividedSquare(), carrier (external));

    const double env = input.envelope();
    sinceEdge = edge.direction > 0 ? 0.0 : sinceEdge + 1.0 / fs;

    // Pulses pass while the level is up and the comparator keeps firing. After 40 ms without an edge the note is
    // gone (or Confusion has lost it) and the loop is left to float at its last frequency.
    open = env > (open ? 0.5 * values.gateOpen : values.gateOpen) && sinceEdge < 0.04;
    gate += (open ? gateAttack : gateRelease) * ((open ? 1.0 : 0.0) - gate);

    return { pll.process (edge, wasHigh, open, env), gate };
}
} // namespace pllglitch
