#include "GlitchEngine.h"
#include <algorithm>
#include <cmath>

namespace pllglitch
{
static constexpr double pi = 3.14159265358979323846;
static constexpr double pulseLevel = 0.12;      // -18 dBFS square: a few dB above a DI peaking near -6 dBFS once the pick attack is over

static double dbToGain (double db) { return std::pow (10.0, db / 20.0); }

void GlitchEngine::prepare (double sampleRate)
{
    fs = sampleRate;
    // The loop runs at 352.8 kHz or more at every host rate up to 192 kHz.
    int log2 = 0;
    while ((fs * (1 << log2)) < 340000.0 && log2 < 3) ++log2;
    factor = 1 << log2;

    for (auto* r : { &upL, &upR, &upSide, &downL, &downR, &dryL, &dryR }) r->prepare (log2);
    circuit[0].prepare (fs * factor, tickSamples * factor, 0.0, 0x1234567u);
    circuit[1].prepare (fs * factor, tickSamples * factor, 0.16, 0x89abcdeu);

    smooth = 1.0 - std::exp (-tickSamples / (0.008 * fs));
    hpCoef = std::exp (-2.0 * pi * 12.0 / fs);
    powerCoef = 1.0 - std::exp (-1.0 / (0.25 * fs));
    reset();
}

void GlitchEngine::reset()
{
    for (auto* r : { &upL, &upR, &upSide, &downL, &downR, &dryL, &dryR }) r->reset();
    circuit[0].reset();
    circuit[1].reset();
    toneL = toneR = {};
    dryPower = wetPower = 0.0;
    level = 1.0;
    peakIn = peakOut = 0.0;
    hissSeed = 0x5eed1u;
    tickCounter = 0;
    primed = false;
}

void GlitchEngine::setParams (const Params& p)
{
    target = effective (p);
    if (! primed) { now = target; vca = target.routing == Routing::vca ? 1.0 : 0.0; }
}

void GlitchEngine::tick()
{
    const double k = primed ? smooth : 1.0;
    auto follow = [k] (double& x, double to) { x += k * (to - x); if (std::abs (to - x) < 1.0e-6) x = to; };

    now.frequency = target.frequency;
    now.routing = target.routing;
    now.carrierSource = target.carrierSource;
    now.autoLevel = target.autoLevel;
    follow (now.glitch, target.glitch);
    follow (now.confusion, target.confusion);
    follow (now.lockUp, target.lockUp);
    follow (now.carrierHz, target.carrierHz);
    follow (now.inputGainDb, target.inputGainDb);
    follow (now.outputGainDb, target.outputGainDb);
    follow (now.mix, target.mix);
    follow (now.sensitivity, target.sensitivity);
    follow (now.tracking, target.tracking);
    follow (now.instability, target.instability);
    follow (now.noise, target.noise);
    follow (now.width, target.width);
    follow (now.shape, target.shape);
    follow (now.dynamics, target.dynamics);
    follow (vca, target.routing == Routing::vca ? 1.0 : 0.0);

    inGain = dbToGain (now.inputGainDb);
    outGain = dbToGain (now.outputGainDb);
    dryGain = std::min (1.0, 2.0 - 2.0 * now.mix);
    wetGain = std::min (1.0, 2.0 * now.mix);

    // Shape: left of centre rolls the pulse edges off, right of centre lifts them.
    const double cutoff = std::min (14000.0 * std::pow (0.045, std::max (0.0, -now.shape)), 0.45 * fs);
    lpCoef = 1.0 - std::exp (-2.0 * pi * cutoff / fs);
    edgeCoef = 1.0 - std::exp (-2.0 * pi * 2200.0 / fs);
    edgeGain = 2.0 * std::max (0.0, now.shape);

    // Oscillator bleed through the closed gate, and hiss. -90 dBFS or lower at the nominal setting.
    bleed = 0.005 * now.noise * now.noise;
    hiss = 0.002 * now.noise * now.noise;

    if (now.autoLevel)
    {
        // Follow only while something is playing, so tails and silence are not pulled up.
        if (dryPower > 1.0e-6)
            follow (level, std::clamp (std::sqrt (dryPower / (wetPower + 1.0e-9)), 0.1, 2.0));
    }
    else follow (level, 1.0);

    const bool second = now.width > 0.0;
    if (second && ! secondActive) circuit[1].reset();
    secondActive = second;

    circuit[0].tick (now, modulation);
    if (second) circuit[1].tick (now, modulation);
    primed = true;
}

double GlitchEngine::white() noexcept
{
    hissSeed ^= hissSeed << 13; hissSeed ^= hissSeed >> 17; hissSeed ^= hissSeed << 5;
    return static_cast<double> (static_cast<int32_t> (hissSeed)) / 2147483648.0;
}

double GlitchEngine::tone (Tone& s, double x) noexcept
{
    s.hp = hpCoef * (s.hp + x - s.hpX);
    s.hpX = x;
    s.lp += lpCoef * (s.hp - s.lp);
    s.edge += edgeCoef * (s.lp - s.edge);
    return s.lp + edgeGain * (s.lp - s.edge);
}

void GlitchEngine::process (float* left, float* right, int numSamples, const float* sidechain) noexcept
{
    const bool stereo = right != nullptr;
    double osL[Resampler::maxFactor], osR[Resampler::maxFactor], osS[Resampler::maxFactor] {};
    double chopL[Resampler::maxFactor], chopR[Resampler::maxFactor];
    double pulL[Resampler::maxFactor], pulR[Resampler::maxFactor];

    for (int n = 0; n < numSamples; ++n)
    {
        if (tickCounter == 0) tick();
        tickCounter = (tickCounter + 1) % tickSamples;

        auto clean = [] (float x) { return std::isfinite (x) ? std::clamp (static_cast<double> (x), -16.0, 16.0) : 0.0; };
        const double inL = clean (left[n]) * inGain;
        const double inR = stereo ? clean (right[n]) * inGain : inL;
        peakIn = std::max ({ peakIn, std::abs (inL), std::abs (inR) });

        upL.up (inL, osL);
        if (stereo) upR.up (inR, osR);
        if (sidechain != nullptr) upSide.up (clean (sidechain[n]), osS);

        for (int i = 0; i < factor; ++i)
        {
            const double l = osL[i], r = stereo ? osR[i] : l;
            const double mid = 0.5 * (l + r);
            const double w = now.width;

            const auto a = circuit[0].process (voltsPerFullScale * (mid + w * (l - mid)), osS[i]);
            auto b = a;
            if (secondActive)
            {
                b = circuit[1].process (voltsPerFullScale * (mid + w * (r - mid)), osS[i]);
                b.pulse = a.pulse + w * (b.pulse - a.pulse);
                b.gate = a.gate + w * (b.gate - a.gate);
            }

            // Mix path: the pulses themselves. VCA path: the pulses open and close the clean signal, which passes
            // untouched while no note is being tracked.
            pulL[i] = a.pulse * std::max (a.gate, bleed);
            pulR[i] = b.pulse * std::max (b.gate, bleed);
            chopL[i] = l * (1.0 - a.gate * (0.5 - 0.5 * a.pulse));
            chopR[i] = r * (1.0 - b.gate * (0.5 - 0.5 * b.pulse));

            const double dyn = now.dynamics > 0.0
                ? 1.0 + now.dynamics * (std::min (1.6, circuit[0].envelopeVolts() / 0.5) - 1.0) : 1.0;
            const double mixAmount = (1.0 - vca) * pulseLevel * dyn;
            pulL[i] = mixAmount * pulL[i] + vca * 1.4 * chopL[i];
            pulR[i] = mixAmount * pulR[i] + vca * 1.4 * chopR[i];
        }

        // The guitar goes through the same resampling filters as the pulses, so the two stay phase-aligned.
        const double cleanL = dryL.down (osL);
        const double cleanR = stereo ? dryR.down (osR) : cleanL;
        const double wetL = level * tone (toneL, downL.down (pulL) + hiss * white());
        const double wetR = stereo ? level * tone (toneR, downR.down (pulR) + hiss * white()) : wetL;

        dryPower += powerCoef * (0.5 * (cleanL * cleanL + cleanR * cleanR) - dryPower);
        wetPower += powerCoef * (0.5 * (wetL * wetL + wetR * wetR) / (level * level) - wetPower);

        const double outL = outGain * (dryGain * cleanL + wetGain * wetL);
        const double outR = outGain * (dryGain * cleanR + wetGain * wetR);
        peakOut = std::max ({ peakOut, std::abs (outL), std::abs (outR) });
        left[n] = static_cast<float> (outL);
        if (stereo) right[n] = static_cast<float> (outR);
    }
}

Telemetry GlitchEngine::telemetry() noexcept
{
    const auto& c = circuit[0];
    Telemetry t;
    t.inputPeak = peakIn;
    t.outputPeak = peakOut;
    t.outputHz = c.vcoHz();
    t.trackedHz = c.inputHz();
    t.controlVolts = c.controlVolts();
    t.errorActivity = c.errorActivity();
    t.gateOpen = c.isGateOpen();
    t.held = c.isHeld();
    peakIn = peakOut = 0.0;
    return t;
}
} // namespace pllglitch
