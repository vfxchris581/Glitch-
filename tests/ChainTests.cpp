// Tests for the chop, the plate, the drawn curves and how they join the pedal. No JUCE.
//   pllglitch-chain-tests [path to tests/data]
#include "../src/dsp/Denormals.h"
#include "../src/dsp/EffectChain.h"
#include "ReferenceCases.h"
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>

using namespace pllglitch;
using namespace test;

// Counts heap use while the audio thread is supposed to be running.
static bool watching = false;
static int allocations = 0;
#if defined (__GNUC__) && ! defined (__clang__)
 #pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif
void* operator new (std::size_t n) { if (watching) ++allocations; if (void* p = std::malloc (n > 0 ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

struct Rendered { std::vector<float> l, r; std::vector<double> hz, inHz; };

struct Host { bool playing = false; double bpm = 120, start = 0; };

static Rendered run (const std::vector<float>& in, const ChainParams& p, double fs = 48000, Host host = {}, int block = 256,
                     const std::vector<Curve>& curves = {})
{
    auto e = std::make_unique<EffectChain>();
    e->prepare (fs);
    for (size_t i = 0; i < curves.size(); ++i) e->setCurve (static_cast<int> (i), curves[i]);
    e->setParams (p);
    Rendered r { in, in, {}, {} };
    for (size_t n = 0; n < in.size(); n += static_cast<size_t> (block))
    {
        const int c = static_cast<int> (std::min (static_cast<size_t> (block), in.size() - n));
        e->process (r.l.data() + n, r.r.data() + n, c, nullptr, { host.playing, host.bpm, host.start + static_cast<double> (n) / fs * host.bpm / 60.0 });
        const auto t = e->telemetry();
        r.hz.push_back (t.outputHz);
        r.inHz.push_back (t.trackedHz);
    }
    return r;
}

static std::vector<float> sine (double hz, double seconds, double fs, double level = 0.3)
{
    std::vector<float> x (static_cast<size_t> (seconds * fs));
    for (size_t n = 0; n < x.size(); ++n) x[n] = static_cast<float> (level * std::sin (2 * pi * hz * static_cast<double> (n) / fs));
    return x;
}

static double levelBetween (const std::vector<float>& x, double fs, double from, double to)
{
    double s = 0;
    const auto a = static_cast<size_t> (from * fs), b = std::min (x.size(), static_cast<size_t> (to * fs));
    for (size_t n = a; n < b; ++n) s += static_cast<double> (x[n]) * x[n];
    return std::sqrt (s / static_cast<double> (b - a));
}
static double db (double a) { return 20 * std::log10 (a + 1e-12); }

// The pedal passing plain guitar, so chop and plate can be measured on a known signal.
static ChainParams clean()
{
    ChainParams p;
    p.pedal.originalMode = false;
    p.pedal.mix = 0;
    return p;
}
static ChainParams circuitOnly()
{
    ChainParams p;
    p.pedal.originalMode = false;
    p.pedal.mix = 1;
    p.pedal.noise = 0;
    return p;
}

static void regression (const std::string& data)
{
    section ("Regression: 0.9 behaviour");
    std::vector<int16_t> ref (static_cast<size_t> (referenceSamples) * 4);
    FILE* f = std::fopen ((data + "/reference-0.9.i16").c_str(), "rb");
    const size_t got = f != nullptr ? std::fread (ref.data(), 2, ref.size(), f) : 0;
    if (f != nullptr) std::fclose (f);
    check (got == ref.size(), "reference file read (samples)", static_cast<double> (got));
    if (got != ref.size()) return;

    const auto x = referenceInput();
    const auto cases = referenceCases();
    for (size_t c = 0; c < cases.size(); ++c)
    {
        ChainParams p;
        p.pedal = cases[c];
        const auto r = run (x, p, 48000, { true, 133, 7.3 });
        double error = 0, power = 0;
        for (size_t n = 0; n < x.size(); ++n)
        {
            const double was = ref[c * static_cast<size_t> (referenceSamples) + n] / 16384.0;
            error += std::pow (static_cast<double> (r.l[n]) - was, 2);
            power += was * was;
        }
        check (10 * std::log10 (error / power) < -40, "case " + std::to_string (c + 1) + ": difference from the 0.9 recording (dB)", 10 * std::log10 (error / power + 1e-20));

        // Against the bare engine there is no excuse for any difference at all.
        GlitchEngine bare;
        bare.prepare (48000);
        bare.setParams (cases[c]);
        auto bl = x, br = x;
        bare.process (bl.data(), br.data(), static_cast<int> (x.size()));
        check (bl == r.l && br == r.r, "case " + std::to_string (c + 1) + ": chain with everything off is bit-identical to the engine", 1);
    }
}

static void chopTests()
{
    section ("Chop");
    const double fs = 48000;
    const auto x = sine (1000, 4, fs);
    const auto flat = run (x, clean());
    auto p = clean();
    p.chop.on = true;
    p.chop.sync = false;
    p.chop.rateHz = 8;
    p.chop.smooth = 0;

    // Count the gaps in a second.
    auto gaps = [&] (const std::vector<float>& y, double from, double to)
    {
        int count = 0;
        bool loud = true;
        for (double t = from; t < to; t += 0.001)
        {
            const double g = levelBetween (y, fs, t, t + 0.002) / levelBetween (flat.l, fs, t, t + 0.002);
            if (loud && g < 0.3) { loud = false; ++count; }
            if (g > 0.7) loud = true;
        }
        return count;
    };
    for (double rate : { 2.0, 8.0, 25.0 })
    {
        auto q = p;
        q.chop.rateHz = rate;
        const int g = gaps (run (x, q).l, 1.0, 3.0);
        check (std::abs (g - 2 * rate) <= 1, "free rate " + std::to_string (static_cast<int> (rate)) + " per second: gaps in 2 s", g);
    }

    auto q = p;
    for (double d : { 0.0, 0.5, 1.0 })
    {
        q.chop.depth = d;
        const double floor = levelBetween (run (x, q).l, fs, 1.095, 1.12) / levelBetween (flat.l, fs, 1.095, 1.12);
        check (std::abs (floor - (1 - d)) < 0.01, "depth " + std::to_string (d).substr (0, 3) + ": level left in the gap", floor);
    }

    // Host lock: 1/8 at 120 bpm is 250 ms per step, gate half open. Start in the middle of a step.
    auto s = p;
    s.chop.sync = true;
    s.chop.division = 6;
    const auto y = run (x, s, fs, { true, 120, 32.75 });
    auto edge = [&] (double around)
    {
        for (double t = around - 0.02; t < around + 0.02; t += 0.0005)
            if (levelBetween (y.l, fs, t, t + 0.001) / levelBetween (flat.l, fs, t, t + 0.001) > 0.5) return t + 0.0005;
        return -1.0;
    };
    double worst = 0;
    for (int k = 0; k < 12; ++k) { const double due = 0.125 + 0.25 * k; if (due < 3.9) worst = std::max (worst, std::abs (edge (due) - due)); }
    check (worst < 0.0015, "locked to the host: worst step start error (s)", worst);
    const auto again = run (x, s, fs, { true, 120, 32.75 }, 64);
    double diff = 0;
    for (size_t n = 0; n < x.size(); ++n) diff = std::max (diff, std::abs (static_cast<double> (again.l[n]) - y.l[n]));
    check (diff < 1e-5, "same place in the song chops the same at another buffer size (largest difference)", diff);

    // Swing at full: off-steps start three quarters through the pair.
    auto w = s;
    w.chop.swing = 1;
    const auto z = run (x, w, fs, { true, 120, 0 });
    const double early = levelBetween (z.l, fs, 1.26, 1.36) / levelBetween (flat.l, fs, 1.26, 1.36), late = levelBetween (z.l, fs, 1.378, 1.40) / levelBetween (flat.l, fs, 1.378, 1.40);
    check (early < 0.05 && late > 0.8, "swing moves the off-step from 250 to 375 ms (level after)", late);

    for (int pattern = 0; pattern <= numChopPatterns; ++pattern)
    {
        auto c = s;
        c.chop.pattern = pattern;
        c.chop.custom = { 1, 0, 0.5f, 0, 0, 1, 0, 0.25f, 1, 1, 0, 0, 0, 0, 0, 0.75f };
        const auto v = run (x, c, fs, { true, 120, 0 });
        const auto& steps = pattern < numChopPatterns ? chopPatterns[pattern].steps : c.chop.custom;
        double off = 0;
        for (int k = 0; k < chopSteps - 1; ++k)
        {
            const double t = 0.25 * k + 0.05;
            off = std::max (off, std::abs (levelBetween (v.l, fs, t, t + 0.05) / levelBetween (flat.l, fs, t, t + 0.05) - static_cast<double> (steps[static_cast<size_t> (k)])));
        }
        check (off < 0.02, std::string (pattern < numChopPatterns ? chopPatterns[pattern].name : "Custom") + ": every step at its level (worst error)", off);
    }

    // Shape: compare the first and second half of a sounding step.
    auto balance = [&] (double shape)
    {
        auto c = s;
        c.chop.shape = shape;
        c.chop.gate = 1;
        const auto v = run (x, c, fs, { true, 120, 0 });
        return db (levelBetween (v.l, fs, 1.01, 1.12)) - db (levelBetween (v.l, fs, 1.13, 1.24));
    };
    check (balance (-1) > 12 && balance (1) < -12 && std::abs (balance (0)) < 0.2, "shape: plucked, square and swelling steps (plucked, dB)", balance (-1));

    // Clicks: the envelope itself must stay smooth, so look at the slope on a low sine.
    const auto low = sine (50, 2, fs);
    auto c = p;
    c.chop.rateHz = 40;
    const auto v = run (low, c);
    double step = 0;
    for (size_t n = 100; n < v.l.size(); ++n) step = std::max (step, std::abs (static_cast<double> (v.l[n]) - v.l[n - 1]));
    check (step < 0.025, "hardest edges at the fastest rate: largest sample step on a 0.3 sine", step);
}

static void plateTests()
{
    section ("Plate reverb");
    auto burst = [] (const PlateParams& q, double fs, double seconds, std::vector<double>& l, std::vector<double>& r)
    {
        PlateReverb plate;
        plate.prepare (fs);
        plate.update (q);
        l.resize (static_cast<size_t> (seconds * fs));
        r = l;
        uint32_t s = 1;
        for (size_t n = 0; n < l.size(); ++n)
        {
            s = s * 1664525u + 1013904223u;
            const double x = static_cast<double> (n) < 0.03 * fs ? 0.3 * static_cast<int32_t> (s) / 2147483648.0 : 0.0;
            plate.process (x, l[n], r[n]);
        }
    };
    // Schroeder integration; optional one-pole split for the band.
    auto decayTime = [] (std::vector<double> x, double fs, double from, int band)
    {
        // Four poles, or the slow end of the spectrum leaks in and is all that is left to measure.
        const double c = 1 - std::exp (-2 * pi * (band == 1 ? 500.0 : 5000.0) / fs);
        if (band != 0)
            for (int stage = 0; stage < 4; ++stage) { double lp = 0; for (auto& v : x) { lp += c * (v - lp); v = band == 1 ? lp : v - lp; } }
        std::vector<double> e (x.size());
        double sum = 0;
        for (size_t n = x.size(); n-- > 0;) { sum += x[n] * x[n]; e[n] = sum; }
        const size_t z = static_cast<size_t> (from * fs);
        double t5 = 0;
        for (size_t n = z; n < e.size(); ++n)
        {
            const double d = 10 * std::log10 (e[n] / e[z]);
            if (t5 == 0 && d < -5) t5 = static_cast<double> (n) / fs;
            if (d < -35) return 2 * (static_cast<double> (n) / fs - t5);
        }
        return -1.0;
    };
    std::vector<double> l, r;
    PlateParams q;
    q.damping = 0;
    q.preDelayMs = 0;
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (double t : { 1.0, 3.0, 10.0 })
        {
            q.decaySeconds = t;
            burst (q, fs, 1.3 * t, l, r);
            const double got = decayTime (l, fs, 0.05, 0);
            check (std::abs (got / t - 1) < 0.2, std::to_string (static_cast<int> (fs)) + " Hz, decay " + std::to_string (static_cast<int> (t)) + " s: measured (s)", got);
        }

    const double fs = 48000;
    q = {};
    q.decaySeconds = 3;
    q.damping = 0;
    burst (q, fs, 4, l, r);
    const double bright = decayTime (l, fs, 0.05, 2), lowOpen = decayTime (l, fs, 0.05, 1);
    q.damping = 0.8;
    burst (q, fs, 4, l, r);
    const double dark = decayTime (l, fs, 0.05, 2), lowDamped = decayTime (l, fs, 0.05, 1);
    check (dark < 0.5 * bright && lowDamped > 0.7 * lowOpen, "damping shortens the top, not the bottom (top above 5 kHz, s)", dark);

    auto onset = [&] (double ms)
    {
        PlateParams o;
        o.preDelayMs = ms;
        burst (o, fs, 0.5, l, r);
        for (size_t n = 0; n < l.size(); ++n) if (std::abs (l[n]) + std::abs (r[n]) > 1e-3) return 1000.0 * static_cast<double> (n) / fs;
        return -1.0;
    };
    const double d0 = onset (0), d100 = onset (100);
    check (std::abs (d100 - d0 - 100) < 1, "pre-delay of 100 ms moves the onset by (ms)", d100 - d0);

    // Diffusion: share of samples in the early response that carry energy. Separate echoes leave most of them empty.
    auto density = [&] (double diffusion)
    {
        PlateReverb plate;
        plate.prepare (fs);
        PlateParams o;
        o.diffusion = diffusion;
        o.preDelayMs = 0;
        o.modulation = 0;
        plate.update (o);
        std::vector<double> h (4800);
        double dummy;
        for (size_t n = 0; n < h.size(); ++n) plate.process (n == 0 ? 1.0 : 0.0, h[n], dummy);
        double m = 0;
        for (double v : h) m = std::max (m, std::abs (v));
        int busy = 0;
        for (double v : h) busy += std::abs (v) > 0.05 * m;
        return static_cast<double> (busy) / static_cast<double> (h.size());
    };
    check (density (0.9) > 2 * density (0.05), "diffusion fills the space between echoes (busy samples, ratio)", density (0.9) / density (0.05));

    auto correlation = [&] (double width)
    {
        PlateParams o;
        o.width = width;
        burst (o, fs, 1.5, l, r);
        double lr = 0, ll = 0, rr = 0;
        for (size_t n = 9600; n < l.size(); ++n) { lr += l[n] * r[n]; ll += l[n] * l[n]; rr += r[n] * r[n]; }
        return lr / std::sqrt (ll * rr);
    };
    check (correlation (0) > 0.9999, "width 0 is mono (correlation)", correlation (0));
    check (std::abs (correlation (1)) < 0.35, "width 1 is decorrelated (correlation)", correlation (1));

    // Modulation spreads a steady tone's tail.
    auto spread = [&] (double amount)
    {
        PlateReverb plate;
        plate.prepare (fs);
        PlateParams o;
        o.modulation = amount;
        o.decaySeconds = 8;
        o.damping = 0;
        plate.update (o);
        std::vector<float> tail (96000);
        double a, b;
        for (int n = 0; n < 96000 + 48000; ++n)
        {
            plate.process (n < 48000 ? 0.3 * std::sin (2 * pi * 2000 * n / fs) : 0.0, a, b);
            if (n >= 48000) tail[static_cast<size_t> (n - 48000)] = static_cast<float> (a);
        }
        return db (toneLevel (tail, 2000, fs)) - db (rms (tail));
    };
    check (spread (0) - spread (1) > 6, "modulation breaks up a ringing tone (dB)", spread (0) - spread (1));

    // Longest decay, full diffusion, a minute of loud input.
    PlateReverb plate;
    plate.prepare (fs);
    PlateParams o;
    o.decaySeconds = 20;
    o.diffusion = 1;
    o.modulation = 1;
    o.damping = 0;
    plate.update (o);
    double peak = 0, a, b;
    for (int n = 0; n < 48000 * 60; ++n) { plate.process (0.5 * std::sin (2 * pi * (100 + n * 0.0005) * n / fs), a, b); peak = std::max ({ peak, std::abs (a), std::abs (b) }); }
    check (std::isfinite (peak) && peak < 12, "a minute at the longest decay stays bounded (peak)", peak);
}

static void chopReverbTests()
{
    section ("Chop Reverb send");
    const double fs = 48000;
    const auto x = sine (400, 4, fs);
    auto p = clean();
    p.chop.on = true;
    p.chop.division = 3;            // 1/4 at 120 bpm: 250 ms on, 250 ms off
    p.chop.smooth = 0;
    p.plateOn = true;
    p.plateLevel = 1;
    p.plateSend = 0;
    p.plate.preDelayMs = 0;
    const Host h { true, 120, 0 };
    auto gap = [&] (const ChainParams& q) { return db (levelBetween (run (x, q, fs, h).l, fs, 2.80, 2.98)); };
    auto dry = p;
    dry.chopSend = 0;
    check (gap (dry) < -90, "send 0: gaps are silent (dB)", gap (dry));
    auto half = p, full = p;
    half.chopSend = 0.5;
    full.chopSend = 1;
    check (gap (full) > -40, "send 1: the tail fills the gaps (dB)", gap (full));
    check (std::abs (gap (full) - gap (half) - 6.02) < 0.3, "half the send is 6 dB less tail (dB)", gap (full) - gap (half));

    // The tail has to outlive the last chop at its own decay, untouched by the gate.
    auto once = full;
    once.chop.pattern = numChopPatterns;
    once.chop.custom = {};
    once.chop.custom[0] = 1;
    once.plate.decaySeconds = 2;
    const auto y = run (x, once, fs, h);
    const double fall = (db (levelBetween (y.l, fs, 0.6, 0.8)) - db (levelBetween (y.l, fs, 1.6, 1.8)));
    check (fall > 20 && fall < 45, "after a single chop the tail falls about 30 dB per second (dB)", fall);

    auto off = full;
    off.chop.on = false;
    const auto base = run (x, clean(), fs, h), z = run (x, off, fs, h);
    check (z.l == base.l, "chop off: the chop send carries nothing", 1);
    off.plateSend = 1;
    check (run (x, off, fs, h).l != base.l, "plate send works without the chop", 1);
}

static void curveTests()
{
    section ("Curves: drawing and editing");
    // A messy stroke, right to left with a wobble, over the middle of a sine.
    Curve c = Curve::shape (4);
    const Curve before = c;
    std::vector<Curve::Sample> stroke;
    auto target = [] (double x) { return 0.5 + 0.35 * std::sin (17 * x) * std::cos (5 * x * x); };
    for (int i = 0; i <= 70; ++i) { const double t = 0.8 - 0.5 * i / 70.0; stroke.push_back ({ t, target (t) }); }
    c.draw (stroke);
    double inside = 0, outside = 0;
    for (double t = 0; t <= 1; t += 0.001)
    {
        if (t > 0.302 && t < 0.798) inside = std::max (inside, std::abs (c.evaluate (t) - target (t)));
        if (t < 0.299 || t > 0.801) outside = std::max (outside, std::abs (c.evaluate (t) - before.evaluate (t)));
    }
    check (inside < 0.015, "freehand: worst distance from the stroke", inside);
    check (outside < 1e-6, "freehand: the rest of the curve does not move", outside);
    check (c.nodes().size() < 40, "freehand: stays editable (nodes)", static_cast<double> (c.nodes().size()));

    Curve st = Curve::shape (4);
    for (int k = 11; k >= 4; --k) st.fill (k / 16.0, (k + 1) / 16.0, (k % 3) * 0.5);
    st.fill (6 / 16.0, 7 / 16.0, 0.25);
    double stepError = 0, stepOutside = 0;
    for (double t = 0.0005; t < 1; t += 0.001)
    {
        const int k = static_cast<int> (t * 16);
        if (k >= 4 && k < 12) stepError = std::max (stepError, std::abs (st.evaluate (t) - (k == 6 ? 0.25 : (k % 3) * 0.5)));
        else stepOutside = std::max (stepOutside, std::abs (st.evaluate (t) - before.evaluate (t)));
    }
    check (stepError < 1e-9 && stepOutside < 1e-9, "grid drawing: exact steps, rest untouched (worst error)", std::max (stepError, stepOutside));

    uint32_t s = 5;
    auto rnd = [&s] { s = s * 1664525u + 1013904223u; return static_cast<double> (s >> 8) / 16777216.0; };
    bool sane = true;
    Curve f;
    for (int i = 0; i < 3000; ++i)
    {
        const int n = static_cast<int> (rnd() * static_cast<double> (f.nodes().size()));
        switch (static_cast<int> (rnd() * 10))
        {
            case 0: f.insert (rnd(), rnd()); break;
            case 1: f.remove (n); break;
            case 2: f.move (n, rnd() * 3 - 1, rnd() * 3 - 1); break;
            case 3: f.setHandle (n, rnd() > 0.5, rnd() * 2 - 1, rnd() * 4 - 2, rnd() > 0.5); break;
            case 4: f.makeSmooth (n); break;
            case 5: f.reverse(); break;
            case 6: f.invert(); break;
            case 8: f.fill (rnd(), rnd(), rnd()); break;
            case 7: { std::vector<Curve::Sample> v; double x = rnd(); for (int k = 0; k < 20; ++k) v.push_back ({ x += 0.1 * (rnd() - 0.5), rnd() }); f.draw (v); break; }
            default: if (i % 50 == 0) f.smoothOut();
        }
        sane = sane && f.nodes().size() >= 2 && f.nodes().size() <= Curve::maxNodes && f.nodes().front().x == 0.0 && f.nodes().back().x == 1.0;
        double last = 0;
        for (auto& p : f.nodes()) { sane = sane && p.x >= last && p.y >= 0 && p.y <= 1; last = p.x; }
        for (double t = 0; t <= 1; t += 0.07) { const double y = f.evaluate (t); sane = sane && y >= 0 && y <= 1; }
    }
    check (sane, "3000 random edits leave a valid curve", static_cast<double> (f.nodes().size()));

    Curve k = Curve::shape (12);
    const auto t0 = k.table();
    k.insert (0.37);
    k.insert (0.71);
    const auto t1 = k.table();
    double moved = 0;
    for (size_t i = 0; i < t0.size(); ++i) moved = std::max (moved, static_cast<double> (std::abs (t0[i] - t1[i])));
    check (moved < 1e-5, "adding a point does not change the shape", moved);
    k.reverse();
    k.reverse();
    k.invert();
    k.invert();
    double back = 0;
    const auto t2 = k.table();
    for (size_t i = 0; i < t0.size(); ++i) back = std::max (back, static_cast<double> (std::abs (t2[i] - t1[i])));
    check (back < 1e-5, "reverse twice and invert twice come back", back);
    double bend = 0;
    const Curve sn = Curve::shape (4);
    for (double t = 0; t <= 1; t += 0.01) bend = std::max (bend, std::abs (sn.evaluate (t) - (0.5 - 0.5 * std::cos (2 * pi * t))));
    check (bend < 0.005, "the Bezier sine is a sine (worst error)", bend);
    const Curve bad (std::vector<CurveNode> { { std::nan (""), 1 }, { 5, -3, 9, 9, -9, 9 }, { 0.5, 0.2, 7, 0, -7, 0 } });
    check (bad.nodes().size() >= 2 && std::isfinite (bad.evaluate (0.3)), "unusable nodes are cleaned up", static_cast<double> (bad.nodes().size()));

    section ("Curves: playback");
    const double fs = 48000;
    auto play = [&] (const CurveParams& p, Transport t, double seconds, int pickAt = -1)
    {
        CurvePlayer player;
        player.setCurve (Curve::shape (1));         // a ramp reads out its own position
        player.prepare (fs);
        std::vector<double> y;
        for (int n = 0; n < static_cast<int> (seconds * fs / 16); ++n)
        {
            y.push_back (player.tick (p, t, 16, n == pickAt, n == 0));
            t.ppq += 16 * t.bpm / 60 / fs;
        }
        return y;
    };
    auto near = [&] (const std::vector<double>& y, double seconds, double value) { return std::abs (y[static_cast<size_t> (seconds * fs / 16)] - value) < 0.003; };
    CurveParams p;
    p.on = true;
    p.length = 5;       // one bar: 2 s at 120
    auto y = play (p, { true, 120, 6.0 }, 4);
    check (near (y, 0.1, 0.55) && near (y, 1.1, 0.05) && near (y, 3.05, 0.025), "synced: starts mid-bar and loops on the bar line (value at 0.1 s)", y[300]);
    y = play (p, { true, 120, -2.0 }, 1.5);
    check (near (y, 0.5, 0.75) && near (y, 1.2, 0.1), "synced: pre-roll before bar 1 (value at 0.5 s)", y[1500]);
    y = play (p, { false, 60, 0 }, 3);
    check (near (y, 1.0, 0.25), "synced, transport stopped: keeps running at the host tempo", y[3000]);
    p.direction = Direction::reverse;
    y = play (p, { true, 120, 0 }, 3);
    check (near (y, 0.5, 0.75) && near (y, 2.5, 0.75), "reverse", y[1500]);
    p.direction = Direction::pingPong;
    y = play (p, { true, 120, 0 }, 4);
    check (near (y, 1.0, 0.5) && near (y, 3.0, 0.5) && near (y, 1.9, 0.95) && near (y, 2.1, 0.95), "ping-pong turns round at the end", y[3000]);
    p.direction = Direction::forward;
    p.sync = false;
    p.seconds = 0.5;
    y = play (p, { false, 120, 0 }, 1.2);
    check (near (y, 0.25, 0.5) && near (y, 0.75, 0.5), "free: 0.5 s loop", y[750]);
    p.loop = false;
    y = play (p, { false, 120, 0 }, 3, 3000);
    check (near (y, 0.25, 0.5) && near (y, 0.9, 1.0) && near (y, 1.25, 0.5) && near (y, 2.5, 1.0), "loop off: runs once, waits at the end, restarts on a pick", y[2700]);
}

// Median frequency between two times.
static double medianHz (const std::vector<double>& hz, double fs, int block, double from, double to)
{
    std::vector<double> v (hz.begin() + static_cast<std::ptrdiff_t> (from * fs / block), hz.begin() + static_cast<std::ptrdiff_t> (to * fs / block));
    std::sort (v.begin(), v.end());
    return v[v.size() / 2];
}

static void destinationTests()
{
    section ("Curves: destinations");
    const double fs = 48000;
    const auto x = pluck (110, 4, fs);
    auto with = [&] (Destination d, const Curve& c, double amount = 1, ChainParams p = circuitOnly(), double seconds = 4)
    {
        p.curves[0].on = true;
        p.curves[0].destination = d;
        p.curves[0].amount = amount;
        p.curves[0].sync = false;
        p.curves[0].seconds = seconds;
        return run (x, p, fs, {}, 16, { c });
    };
    auto level = [] (double y) { return Curve ({ { 0, y }, { 1, y } }); };
    auto spectralCents = [&] (const std::vector<float>& y, double hz)
    {
        double best = 0, at = 0;
        for (double c = -80; c <= 80; c += 2) { const double a = toneLevel (y, hz * std::pow (2, c / 1200), fs, 48000, 48000); if (a > best) { best = a; at = c; } }
        return at;
    };

    // The guitar plays A2 throughout. The loop has to go where the drawing says, in the actual audio.
    for (double hz : { 60.0, 164.8, 440.0, 1000.0 })
    {
        const auto r = with (Destination::reference, level (std::log2 (hz / 41.2034) / 5));
        check (std::abs (spectralCents (r.l, 2 * hz)) <= 6, "PLL reference drawn at " + std::to_string (static_cast<int> (hz)) + " Hz: output an octave above it (cents off)", spectralCents (r.l, 2 * hz));
    }
    {
        const auto r = with (Destination::reference, Curve::shape (1));
        double worst = 0;
        for (double t = 1.0; t < 3.8; t += 0.1) worst = std::max (worst, std::abs (cents (medianHz (r.inHz, fs, 16, t - 0.02, t + 0.02), referenceHzFor (t / 4))));
        check (worst < 60, "a drawn sweep over five octaves in 4 s: worst lag (cents)", worst);
        const auto half = with (Destination::reference, level (std::log2 (440 / 41.2034) / 5), 0.5);
        const double c = cents (medianHz (half.inHz, fs, 16, 1, 2), std::sqrt (110.0 * 440.0));
        check (std::abs (c) < 6, "amount 50 %: halfway between string and drawing (cents off)", c);
    }
    for (int n : { 2, 3, 5, 7, 12, 33, 64 })
    {
        const auto r = with (Destination::multiplier, level ((std::log2 (static_cast<double> (n)) - 1) / 5));
        const double c = spectralCents (r.l, 110.0 * n);
        check (std::abs (c) <= 6 && toneLevel (r.l, 110.0 * n * std::pow (2, c / 1200), fs, 48000, 48000) > 0.03, "frequency multiplication x" + std::to_string (n) + " (cents off)", c);
    }
    for (double st : { -12.0, -5.0, 7.0, 19.0 })
    {
        const auto r = with (Destination::pitch, level (0.5 + st / 48));
        const double c = spectralCents (r.l, 220 * std::pow (2, st / 12));
        check (std::abs (c) <= 6, "pitch " + std::to_string (static_cast<int> (st)) + " semitones (cents off)", c);
    }
    {
        // A drawn step has to be heard at once, not at the loop's own speed.
        const auto r = with (Destination::pitch, Curve ({ { 0, 0.5 }, { 0.5, 0.5 }, { 0.5, 0.75 }, { 1, 0.75 } }));
        double arrive = 9;
        for (size_t i = static_cast<size_t> (2 * fs / 16); i + 4 < r.hz.size(); ++i)
            if (std::abs (cents (r.hz[i], 440)) < 40) { arrive = static_cast<double> (i) * 16 / fs - 2; break; }
        check (arrive < 0.003, "a 12 semitone jump arrives after (s)", arrive);
        check (std::abs (spectralCents (with (Destination::pitch, level (0.5)).l, 220)) <= 2, "pitch curve at centre leaves the note alone (cents)", spectralCents (with (Destination::pitch, level (0.5)).l, 220));
    }

    // Glitch, Confusion and Lock-Up: a flat drawing equals the knob at that value, so it is the same circuit control.
    struct Knob { Destination d; double Params::* knob; const char* name; };
    for (const Knob& k : { Knob { Destination::glitch, &Params::glitch, "Glitch" }, Knob { Destination::confusion, &Params::confusion, "Confusion" }, Knob { Destination::lockUp, &Params::lockUp, "Lock-Up" } })
    {
        auto p = circuitOnly();
        p.pedal.*(k.knob) = 0.625;
        const auto knob = run (x, p, fs, {}, 16);
        check (with (k.d, level (0.625)).l == knob.l, std::string (k.name) + ": drawn at 62.5 % is bit-identical to the knob there", 1);
        check (with (k.d, level (0.625), 0).l == run (x, circuitOnly(), fs, {}, 16).l, std::string (k.name) + ": amount 0 changes nothing", 1);
    }

    auto p = clean();
    p.chop.on = true;
    p.chop.sync = false;
    p.chop.smooth = 0;
    const auto tone = sine (1000, 4, fs);
    p.curves[0].on = true;
    p.curves[0].sync = false;
    p.curves[0].seconds = 4;
    auto count = [&] (const std::vector<float>& v, double from, double to)
    {
        int n = 0;
        bool loud = true;
        for (double t = from; t < to; t += 0.001) { const double a = levelBetween (v, fs, t, t + 0.002); if (loud && a < 0.06) { loud = false; ++n; } if (a > 0.15) loud = true; }
        return n;
    };
    p.curves[0].destination = Destination::chopRate;
    const auto rate = run (tone, p, fs, {}, 16, { Curve ({ { 0, 0.5 }, { 0.5, 0.5 }, { 0.5, 0.8 }, { 1, 0.8 } }) });
    const int slowCount = count (rate.l, 0.2, 1.8), fastCount = count (rate.l, 2.2, 3.8);
    check (std::abs (slowCount - 1.6 * chopRateFor (0.5)) < 1.6 && std::abs (fastCount - 1.6 * chopRateFor (0.8)) < 1.6, "Chop rate: free, drawn from 3.2 to 14.5 per second (gaps in 1.6 s)", fastCount);
    p.chop.sync = true;
    const auto div = run (tone, p, fs, { true, 120, 0 }, 16, { Curve ({ { 0, 3.0 / 13 }, { 0.5, 3.0 / 13 }, { 0.5, 9.0 / 13 }, { 1, 9.0 / 13 } }) });
    check (std::abs (count (div.l, 0.01, 1.99) - 4) <= 0 && std::abs (count (div.l, 2.01, 3.99) - 16) <= 1, "Chop rate: synced, drawn from 1/4 to 1/16 (gaps in 2 s)", count (div.l, 2.01, 3.99));
    p.chop.sync = false;
    p.curves[0].destination = Destination::chopDepth;
    const auto depth = run (tone, p, fs, {}, 16, { Curve ({ { 0, 0 }, { 0.5, 0 }, { 0.5, 1 }, { 1, 1 } }) });
    check (count (depth.l, 0.1, 1.9) == 0 && count (depth.l, 2.1, 3.9) > 10, "Chop depth: drawn from nothing to full", count (depth.l, 2.1, 3.9));

    // Four at once, each on its own.
    auto four = circuitOnly();
    four.chop.on = true;
    four.chop.sync = false;
    const Destination ds[4] { Destination::pitch, Destination::glitch, Destination::chopDepth, Destination::multiplier };
    std::vector<Curve> shapes { level (0.75), level (0.0), level (0.0), level (0.2) };
    for (size_t i = 0; i < 4; ++i) { four.curves[i].on = true; four.curves[i].destination = ds[i]; }
    const auto all = run (x, four, fs, {}, 16, shapes);
    check (std::abs (spectralCents (all.l, 110 * 4 * 2)) <= 6 && toneLevel (all.l, 880, fs, 48000, 48000) > 0.05, "four curves at once: x4 and +12 semitones (cents off)", spectralCents (all.l, 880));
}

static void systemTests()
{
    section ("Everything on");
    auto p = circuitOnly();
    p.pedal.glitch = 0.5; p.pedal.confusion = 0.5; p.pedal.lockUp = 0.4; p.pedal.width = 1; p.pedal.mix = 0.6;
    p.chop.on = p.plateOn = true;
    p.plateSend = 0.4; p.chopSend = 0.8;
    const Destination ds[4] { Destination::reference, Destination::pitch, Destination::chopRate, Destination::glitch };
    std::vector<Curve> shapes { Curve::shape (1), Curve::shape (4), Curve::shape (7), Curve::shape (3) };
    for (size_t i = 0; i < 4; ++i) { p.curves[i].on = true; p.curves[i].destination = ds[i]; p.curves[i].length = static_cast<int> (i) + 2; }
    p.curves[0].amount = 0.5;

    for (double fs : { 48000.0, 192000.0 })
    {
        auto e = std::make_unique<EffectChain>();
        e->prepare (fs);
        for (int i = 0; i < 4; ++i) e->setCurve (i, shapes[static_cast<size_t> (i)]);
        auto l = pluck (110, 4, fs), r = l;
        allocations = 0;
        watching = true;
        const auto t0 = std::chrono::steady_clock::now();
        for (size_t n = 0; n + 128 <= l.size(); n += 128)
        {
            p.chop.pattern = static_cast<int> (n / 12800) % (numChopPatterns + 1);
            p.plate.preDelayMs = 10 + static_cast<double> ((n / 6400) % 3) * 40;
            e->setParams (p);
            e->process (l.data() + n, r.data() + n, 128, nullptr, { true, 140, static_cast<double> (n) / fs * 140 / 60 });
        }
        const double pc = 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 4;
        watching = false;
        check (allocations == 0, std::to_string (static_cast<int> (fs)) + " Hz: memory allocations while processing", allocations);
        check (pc < 30, std::to_string (static_cast<int> (fs)) + " Hz: CPU, worst case (%)", pc);
    }

    // Free-running, so nothing depends on when the host reports its position.
    const auto x = pluck (110, 2, 48000);
    const auto a = run (x, p, 48000, {}, 512, shapes);
    for (int b : { 1, 37, 2048 }) { const auto c = run (x, p, 48000, {}, b, shapes); check (c.l == a.l && c.r == a.r, "block of " + std::to_string (b) + " is bit-identical to 512", 1); }

    uint32_t s = 11;
    auto rnd = [&s] { s = s * 1664525u + 1013904223u; return static_cast<double> (s >> 8) / 16777216.0; };
    bool finite = true;
    double peak = 0;
    for (int trial = 0; trial < 30; ++trial)
    {
        auto e = std::make_unique<EffectChain>();
        e->prepare (trial % 2 ? 44100 : 96000);
        for (int b = 0; b < 60; ++b)
        {
            ChainParams q;
            q.pedal.originalMode = rnd() > 0.5;
            q.pedal.glitch = rnd(); q.pedal.confusion = rnd(); q.pedal.lockUp = rnd(); q.pedal.width = rnd();
            q.pedal.frequency = static_cast<Frequency> (static_cast<int> (rnd() * 10));
            q.chop.on = rnd() > 0.3; q.chop.sync = rnd() > 0.5; q.chop.rateHz = 0.25 + 40 * rnd(); q.chop.division = static_cast<int> (rnd() * 14);
            q.chop.depth = rnd(); q.chop.gate = rnd(); q.chop.shape = 2 * rnd() - 1; q.chop.swing = rnd(); q.chop.smooth = rnd(); q.chop.pattern = static_cast<int> (rnd() * 13);
            q.plateOn = rnd() > 0.3; q.plateSend = rnd(); q.chopSend = rnd(); q.plateLevel = rnd();
            q.plate = { 0.2 + 20 * rnd(), 250 * rnd(), rnd(), rnd(), rnd(), 1.5 * rnd() };
            for (auto& k : q.curves) k = { rnd() > 0.3, static_cast<Destination> (static_cast<int> (rnd() * 8)), rnd(), rnd() > 0.5, static_cast<int> (rnd() * 10), 0.05 + rnd(), static_cast<Direction> (static_cast<int> (rnd() * 3)), rnd() > 0.5 };
            e->setCurve (b % 4, Curve::shape (static_cast<int> (rnd() * 13)));
            e->setParams (q);
            std::vector<float> l (300), r (300);
            for (size_t n = 0; n < l.size(); ++n) { l[n] = static_cast<float> (2 * rnd() - 1); r[n] = static_cast<float> (std::sin (0.02 * static_cast<double> (n))); }
            e->process (l.data(), trial % 3 ? r.data() : nullptr, 300, nullptr, { rnd() > 0.5, rnd() > 0.9 ? 0 : 30 + 300 * rnd(), rnd() > 0.95 ? std::nan ("") : 1000 * rnd() - 100 });
            for (float v : l) { finite = finite && std::isfinite (v); peak = std::max (peak, std::abs (static_cast<double> (v))); }
        }
    }
    check (finite && peak < 20, "random everything, jumping transport, broken tempo: bounded (peak)", peak);
}

int main (int argc, char** argv)
{
    const ScopedFlushToZero ftz;
    regression (argc > 1 ? argv[1] : "tests/data");
    chopTests();
    plateTests();
    chopReverbTests();
    curveTests();
    destinationTests();
    systemTests();
    return finish();
}
