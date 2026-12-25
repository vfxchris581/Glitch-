// One complete pedal circuit: input stage -> phase-locked loop -> pulse gate, supervised by GlitchBehaviour.
#pragma once
#include "GlitchBehaviour.h"
#include "InputStage.h"
#include "PhaseLockedLoop.h"

namespace pllglitch
{
class CircuitModel
{
public:
    struct Output { double pulse; double gate; };      // pulse -1..1, gate 0..1

    void prepare (double internalRate, int internalSamplesPerTick, double tolerance, uint32_t seed);
    void reset();
    void tick (const Params&);
    Output process (double guitarVolts, double externalClockVolts) noexcept;

    double vcoHz() const noexcept        { return pll.vcoHz(); }
    double inputHz() const noexcept      { return pll.vcoHz() / values.divider; }
    double errorActivity() const noexcept { return pll.errorActivity(); }
    double controlVolts() const noexcept { return pll.controlVolts(); }
    double envelopeVolts() const noexcept { return input.envelope() / values.preGain; }
    bool   isGateOpen() const noexcept   { return open; }
    bool   isHeld() const noexcept       { return behaviour.state() == GlitchBehaviour::State::held; }

private:
    double carrier (double externalVolts) noexcept;

    double fs = 384000.0;
    InputStage input;
    PhaseLockedLoop pll;
    GlitchBehaviour behaviour;
    CircuitValues values;
    double carrierPhase = 0.0;
    bool clockHigh = false, clockToggle = false;
    bool open = false;
    double sinceEdge = 1.0;     // s
    double gate = 0.0, gateAttack = 0.0, gateRelease = 0.0;
};
} // namespace pllglitch
