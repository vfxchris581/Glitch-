// The complete stereo effect: gain staging, oversampling, one or two circuits, routing, tone and level.
// Real-time safe after prepare(): process() neither allocates nor locks. The anti-aliasing filters
// delay the signal by latencySamples(), about 0.1 ms.
#pragma once
#include "CircuitModel.h"
#include "Halfband.h"
#include "Parameters.h"

namespace pllglitch
{
struct Telemetry
{
    double inputPeak = 0, outputPeak = 0;      // linear, since the previous read
    double trackedHz = 0, outputHz = 0;
    double controlVolts = 0, errorActivity = 0;
    bool gateOpen = false, held = false;
};

class GlitchEngine
{
public:
    static constexpr int tickSamples = 16;          // host samples between parameter updates
    static constexpr double voltsPerFullScale = 2.0; // peak volts at the jack that read 0 dBFS

    void prepare (double sampleRate);
    void reset();
    void setParams (const Params&);
    void setModulation (const LoopModulation& m) noexcept { modulation = m; }    // applied at the next tick

    // In place. right may be null (mono). sidechain may be null.
    void process (float* left, float* right, int numSamples, const float* sidechain = nullptr) noexcept;

    Telemetry telemetry() noexcept;
    bool atTick() const noexcept { return tickCounter == 0; }
    int latencySamples() const noexcept { return factor > 2 ? 5 : 3; }
    int oversampling() const noexcept { return factor; }

private:
    struct Tone { double hp = 0, hpX = 0, lp = 0, edge = 0; };

    void tick();
    double tone (Tone&, double) noexcept;
    double white() noexcept;

    double fs = 48000.0;
    int factor = 8, tickCounter = 0;
    Params target, now;
    bool primed = false;

    CircuitModel circuit[2];
    LoopModulation modulation;
    Resampler upL, upR, upSide, downL, downR, dryL, dryR;
    Tone toneL, toneR;

    double smooth = 0.0;
    double inGain = 1, outGain = 1, dryGain = 1, wetGain = 1, vca = 0;
    double lpCoef = 0, hpCoef = 0, edgeCoef = 0, edgeGain = 0;
    double dryPower = 0, wetPower = 0, powerCoef = 0, level = 1;
    double bleed = 0, hiss = 0;
    uint32_t hissSeed = 1;
    double peakIn = 0, peakOut = 0;
    bool secondActive = false;
};
} // namespace pllglitch
