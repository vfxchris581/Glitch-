// Turns the panel into circuit values and runs the lock-up timer. The three main knobs never drive separate
// effects: each one spoils a different part of the same loop, so what one does depends on the other two and on
// the input signal.
#pragma once
#include "CircuitValues.h"
#include "Parameters.h"

namespace pllglitch
{
class GlitchBehaviour
{
public:
    enum class State { idle, held, recovering };

    void prepare (double controlRate, double tolerance);   // tolerance: component spread, 0 = nominal parts
    void reset();

    // Once per control tick. errorActivity comes from the phase comparator (0 locked .. 1 slewing).
    CircuitValues tick (const Params&, double errorActivity, bool gateOpen);

    State state() const noexcept { return current; }

private:
    void runLockUp (const Params&, double errorActivity, bool gateOpen);

    double dt = 1.0e-3, tolerance = 0.0;
    State current = State::idle;
    double timer = 0.0, unlockedFor = 0.0, driftPhase = 0.0;
};
} // namespace pllglitch
