// One complete pedal circuit: input stage -> phase-locked loop -> pulse gate, supervised by GlitchBehaviour.
#pragma once
#include "GlitchBehaviour.h"
#include "InputStage.h"
#include "PhaseLockedLoop.h"

namespace pllglitch
{
// What the drawn curves do to the loop. The defaults mean "nothing": the guitar's own edges go straight in.
struct LoopModulation
{
    double referenceHz = 0.0;           // drawn reference
    double referenceAmount = 0.0;       // 0 = the guitar's pitch .. 1 = the drawn pitch, in between geometrically
    int    multiplier = 0;              // 1..64, 0 = whatever the Frequency switch says
    double pitchRatio = 1.0;
};

class CircuitModel
{
public:
    struct Output { double pulse; double gate; };      // pulse -1..1, gate 0..1

    void prepare (double internalRate, int internalSamplesPerTick, double tolerance, uint32_t seed);
    void reset();
    void tick (const Params&, const LoopModulation& = {});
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
    Edge reference (Edge guitar) noexcept;

    double fs = 384000.0;
    InputStage input;
    PhaseLockedLoop pll;
    GlitchBehaviour behaviour;
    CircuitValues values;
    double carrierPhase = 0.0;
    bool clockHigh = false, clockToggle = false;
    bool open = false;
    double sinceEdge = 1.0;     // s

    // Reference oscillator, used only while a curve moves the pitch.
    LoopModulation modulation;
    int samplesPerTick = 128;
    double period = 0.0, sincePeriod = 1.0;     // internal samples between the guitar's last rising edges
    double ratio = 1.0, ratioStep = 0.0;
    double refPhase = 0.0;
    bool refActive = false, refHigh = false;
    double gate = 0.0, gateAttack = 0.0, gateRelease = 0.0;
};
} // namespace pllglitch
