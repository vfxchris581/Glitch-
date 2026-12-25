#include "EffectChain.h"
#include <algorithm>
#include <cmath>

namespace pllglitch
{
double referenceHzFor (double y) { return 41.2034 * std::pow (2.0, 5.0 * y); }
int    multiplierFor (double y)  { return std::clamp (static_cast<int> (std::lround (std::pow (2.0, 1.0 + 5.0 * y))), 2, 64); }
double semitonesFor (double y)   { return 48.0 * (y - 0.5); }
double chopRateFor (double y)    { return 0.25 * std::pow (160.0, y); }
int    chopDivisionFor (double y) { return static_cast<int> (std::lround (y * (numChopDivisions - 1))); }

void EffectChain::prepare (double sampleRate)
{
    fs = sampleRate;
    engine.prepare (fs);
    chop.prepare (fs);
    plate.prepare (fs);
    for (auto& p : players) p.prepare (fs);
    fastDecay = std::exp (-1.0 / (0.012 * fs));
    slowCoef = 1.0 - std::exp (-1.0 / (0.060 * fs));
    glide = 1.0 - std::exp (-1.0 / (0.010 * fs));
    reset();
}

void EffectChain::reset()
{
    engine.reset();
    chop.reset();
    plate.clear();
    for (auto& p : players) p.reset();
    fast = slow = 0.0;
    sincePick = 1.0;
    wasPlaying = startPending = pickPending = false;
    chopLocked = plateRunning = false;
    plateSend = chopSend = plateLevel = 0.0;
    untilTick = 0;
    primed = false;
}

// A pick is a peak that jumps well above the recent average.
bool EffectChain::detectPick (const float* l, const float* r, int n) noexcept
{
    bool picked = false;
    for (int i = 0; i < n; ++i)
    {
        double x = std::abs (static_cast<double> (l[i]));
        if (r != nullptr) x = std::max (x, std::abs (static_cast<double> (r[i])));
        if (! (x < 16.0)) x = 0.0;
        fast = std::max (x, fast * fastDecay);
        sincePick += 1.0 / fs;
        if (fast > 0.004 && fast > 2.2 * slow && sincePick > 0.08) { picked = true; sincePick = 0.0; slow = fast; }
        slow += slowCoef * (fast - slow);
    }
    return picked;
}

void EffectChain::tick (const Transport& t, bool picked, bool started) noexcept
{
    auto p = target.pedal;
    auto c = target.chop;
    LoopModulation m;
    double semitones = 0.0;

    // Curves run in order, so with two on one destination the later one has the last word. Pitch curves add up.
    for (size_t i = 0; i < players.size(); ++i)
    {
        const auto& k = target.curves[i];
        const double y = players[i].tick (k, t, GlitchEngine::tickSamples, picked, started);
        if (! k.on || k.amount <= 0.0) continue;
        const double a = k.amount;
        auto toward = [a] (double from, double to) { return from + a * (to - from); };
        switch (k.destination)
        {
            case Destination::reference:  m.referenceHz = referenceHzFor (y); m.referenceAmount = a; break;
            case Destination::multiplier:
            {
                const double from = m.multiplier > 0 ? m.multiplier : 1 << octavesFor (p.frequency);
                m.multiplier = std::clamp (static_cast<int> (std::lround (std::pow (2.0, toward (std::log2 (from), std::log2 (static_cast<double> (multiplierFor (y))))))), 1, 64);
                break;
            }
            case Destination::pitch:      semitones += a * semitonesFor (y); break;
            case Destination::glitch:     p.glitch = toward (p.glitch, y); break;
            case Destination::confusion:  p.confusion = toward (p.confusion, y); break;
            case Destination::lockUp:     p.lockUp = toward (p.lockUp, y); break;
            case Destination::chopRate:
                if (c.sync) c.division = static_cast<int> (std::lround (toward (c.division, chopDivisionFor (y))));
                else c.rateHz *= std::pow (chopRateFor (y) / c.rateHz, a);
                break;
            case Destination::chopDepth:  c.depth = toward (c.depth, y); break;
        }
    }
    if (std::abs (semitones) > 1.0e-6) m.pitchRatio = std::pow (2.0, std::clamp (semitones, -48.0, 48.0) / 12.0);

    engine.setParams (p);
    engine.setModulation (m);
    chop.update (c, t.bpm);
    chopLocked = c.sync && t.playing;

    // The plate sleeps when it is off and its tail has died, and wakes up empty.
    if (target.plateOn && ! plateRunning) { plate.clear(); plateRunning = true; }
    if (plateRunning) plate.update (target.plate);
}

void EffectChain::process (float* left, float* right, int numSamples, const float* sidechain, const Transport& host) noexcept
{
    const bool stereo = right != nullptr;
    Transport t = host;
    if (! (t.bpm > 1.0 && t.bpm < 2000.0)) t.bpm = 120.0;
    if (! std::isfinite (t.ppq)) t.ppq = 0.0;
    const double beatsPerSample = t.bpm / (60.0 * fs);
    t.ppq -= engine.latencySamples() * beatsPerSample;      // what leaves the engine now went in that long ago

    if (t.playing && ! wasPlaying) startPending = true;
    wasPlaying = t.playing;

    for (int at = 0; at < numSamples;)
    {
        if (engine.atTick())
        {
            tick (t, pickPending, startPending);
            pickPending = startPending = false;
            untilTick = GlitchEngine::tickSamples;
        }
        const int n = std::min (untilTick, numSamples - at);
        float* l = left + at;
        float* r = stereo ? right + at : nullptr;
        if (detectPick (l, r, n)) pickPending = true;
        engine.process (l, r, n, sidechain != nullptr ? sidechain + at : nullptr);

        const bool chopping = target.chop.on || chop.presence() > 0.0;
        if (! primed)
        {
            plateSend = target.plateSend;
            chopSend = target.chopSend;
            plateLevel = target.plateOn ? target.plateLevel : 0.0;
            primed = true;
        }
        if (chopping || plateRunning)
            for (int i = 0; i < n; ++i)
            {
                const double dryL = static_cast<double> (l[i]), dryR = stereo ? static_cast<double> (r[i]) : dryL;
                const double g = ! chopping ? 1.0 : chopLocked ? chop.at (t.ppq + i * beatsPerSample) : chop.next();
                double outL = dryL * g, outR = dryR * g;

                if (plateRunning)
                {
                    plateSend += glide * (target.plateSend - plateSend);
                    chopSend += glide * (target.chopSend - chopSend);
                    plateLevel += glide * ((target.plateOn ? target.plateLevel : 0.0) - plateLevel);
                    // When the chop is off there is no chopped signal to send.
                    const double wet = chopSend * chop.presence();
                    double a, b;
                    plate.process (0.5 * (plateSend * (dryL + dryR) + wet * (outL + outR)), a, b);
                    outL += plateLevel * (stereo ? a : 0.5 * (a + b));
                    outR += plateLevel * b;
                }
                l[i] = static_cast<float> (outL);
                if (stereo) r[i] = static_cast<float> (outR);
            }
        if (plateRunning && ! target.plateOn && plateLevel < 1.0e-5) plateRunning = false;

        t.ppq += n * beatsPerSample;
        untilTick -= n;
        at += n;
    }
}

ChainTelemetry EffectChain::chainTelemetry() const noexcept
{
    ChainTelemetry c;
    for (size_t i = 0; i < players.size(); ++i) c.curvePosition[i] = players[i].position();
    c.chopStep = target.chop.on ? chop.step() : -1;
    return c;
}
} // namespace pllglitch
