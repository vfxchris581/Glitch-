// Everything between the plugin's input and output:
//
//   guitar -> GlitchEngine (the pedal) -> Chop -+-> out
//                    ^           |              |    ^
//                  curves   Plate Send     Chop Send |
//                                +--> PlateReverb ---+
//
// The plate's return joins after the chop, so its tail rings on through the gaps. With chop, plate and curves off the
// output is GlitchEngine's, bit for bit.
#pragma once
#include "Chop.h"
#include "CurvePlayer.h"
#include "GlitchEngine.h"
#include "PlateReverb.h"
#include "Transport.h"

namespace pllglitch
{
constexpr int numCurves = 4;

struct ChainParams
{
    Params pedal;
    ChopParams chop;

    bool plateOn = false;
    PlateParams plate;
    double plateSend = 0.0;         // from before the chop, 0..1
    double chopSend = 0.5;          // from the chopped signal, 0..1; silent while the chop is off
    double plateLevel = 0.5;        // return, 0..1

    std::array<CurveParams, numCurves> curves;
};

struct ChainTelemetry
{
    std::array<double, numCurves> curvePosition {};
    int chopStep = -1;              // -1 while off
};

// Where a drawn height lands for each destination. The editor uses the same functions for its axis.
double referenceHzFor (double y);       // 41 .. 1319 Hz
int    multiplierFor (double y);        // 2 .. 64, every whole harmonic
double semitonesFor (double y);         // -24 .. 24
double chopRateFor (double y);          // 0.25 .. 40 steps/s
int    chopDivisionFor (double y);

class EffectChain
{
public:
    void prepare (double sampleRate);
    void reset();
    void setParams (const ChainParams& p) { target = p; engine.setParams (p.pedal); }
    void setCurve (int index, const Curve& c) { players[static_cast<size_t> (index)].setCurve (c); }    // message thread

    void process (float* left, float* right, int numSamples, const float* sidechain, const Transport&) noexcept;

    Telemetry telemetry() noexcept { return engine.telemetry(); }
    ChainTelemetry chainTelemetry() const noexcept;
    int latencySamples() const noexcept { return engine.latencySamples(); }

private:
    void tick (const Transport&, bool picked, bool started) noexcept;
    bool detectPick (const float* l, const float* r, int n) noexcept;

    double fs = 48000.0;
    GlitchEngine engine;
    Chop chop;
    PlateReverb plate;
    std::array<CurvePlayer, numCurves> players;
    ChainParams target;

    bool wasPlaying = false, startPending = false, pickPending = false;
    double fast = 0, slow = 0, fastDecay = 0, slowCoef = 0, sincePick = 1.0;
    bool chopLocked = false, plateRunning = false;
    double plateSend = 0, chopSend = 0, plateLevel = 0, glide = 0;
    int untilTick = 0;
    bool primed = false;
};
} // namespace pllglitch
