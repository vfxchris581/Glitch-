// Engine tests. No JUCE, no audio device. Prints the measured value beside every check.
#include "TestSupport.h"
#include "../src/dsp/Denormals.h"
#include "../src/dsp/InputStage.h"
#include <chrono>
#include <cstring>
#include <limits>

using namespace pllglitch;
using namespace test;

// Average loop frequency over [from, to) seconds.
static double meanHz (const Run& r, double fs, double from, double to)
{
    double s = 0; int n = 0;
    for (size_t i = static_cast<size_t> (from * fs / 16); i < static_cast<size_t> (to * fs / 16) && i < r.hz.size(); ++i) { s += r.hz[i]; ++n; }
    return s / n;
}

// Fraction of the time the 30 ms average is more than 50 cents off.
static double errorTime (const Run& r, double hz, double fs, double from)
{
    const size_t w = static_cast<size_t> (0.03 * fs / 16);
    size_t bad = 0, all = 0;
    for (size_t i = static_cast<size_t> (from * fs / 16); i + w < r.hz.size(); i += w)
    {
        double s = 0;
        for (size_t k = 0; k < w; ++k) s += r.hz[i + k];
        ++all;
        if (std::abs (cents (s / static_cast<double> (w), hz)) > 50.0) ++bad;
    }
    return static_cast<double> (bad) / static_cast<double> (all);
}

static void frequencyTracking()
{
    section ("Frequency tracking, all knobs at zero");
    const double fs = 48000;
    for (double f : { 41.2, 55.0, 82.41, 110.0, 146.83, 196.0, 329.63, 659.26, 1318.5 })
    {
        const auto r = render (pluck (f, 1.6, fs), wetOnly(), fs);
        const double c = cents (meanHz (r, fs, 0.6, 1.5), f);
        check (std::abs (c) < 6.0, std::to_string (f).substr (0, 6) + " Hz: error in cents", c);
    }
    // A new note has to be reached in musical time.
    auto x = pluck (110.0, 0.8, fs);
    const auto y = pluck (220.0, 0.8, fs);
    x.insert (x.end(), y.begin(), y.end());
    const auto r = render (x, wetOnly(), fs);
    double settled = 0;
    for (size_t i = static_cast<size_t> (0.8 * fs / 16); i + 60 < r.hz.size(); i += 10)
    {
        double s = 0;
        for (size_t k = 0; k < 60; ++k) s += r.hz[i + k];
        if (std::abs (cents (s / 60, 220.0)) > 50.0) settled = static_cast<double> (i + 60) * 16 / fs - 0.8;
    }
    check (settled < 0.25, "octave jump settles within 250 ms (s)", settled);
}

static void octaveAccuracy()
{
    section ("Octave accuracy: spectrum of the pulse output");
    const double fs = 48000, f = 110.0;
    const auto in = pluck (f, 2.5, fs);
    for (int o = 1; o <= 6; ++o)
    {
        auto p = wetOnly();
        p.frequency = static_cast<Frequency> (o - 1);
        const auto r = render (in, p, fs);
        const double target = f * (1 << o);
        double best = 0, bestHz = 0;
        for (double c = -60; c <= 60; c += 2)
        {
            const double hz = target * std::pow (2.0, c / 1200);
            const double a = toneLevel (r.out, hz, fs, static_cast<size_t> (fs), static_cast<size_t> (fs));
            if (a > best) { best = a; bestHz = hz; }
        }
        check (std::abs (cents (bestHz, target)) <= 6 && best > 0.05, std::to_string (o) + " octave(s) up: peak offset in cents", cents (bestHz, target));
    }
}

static void antiAliasing()
{
    section ("Anti-aliasing");
    // Steady sine in, six octaves up: a 5274 Hz square. Its harmonics can only fold to frequencies we can calculate,
    // from the internal rate and from the host rate, so look exactly there.
    const double in0 = 82.40689, f0 = in0 * 64;
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        std::vector<float> in (static_cast<size_t> (3 * fs));
        for (size_t n = 0; n < in.size(); ++n) in[n] = static_cast<float> (0.3 * std::sin (2 * pi * in0 * static_cast<double> (n) / fs));
        auto p = wetOnly();
        p.frequency = Frequency::oct6;
        p.noise = 0;
        p.instability = 0;
        GlitchEngine e;
        e.prepare (fs);
        const double internal = fs * e.oversampling();
        const auto r = render (in, p, fs);
        const size_t from = static_cast<size_t> (fs);
        const double fund = toneLevel (r.out, f0, fs, from);
        double worst = 0, worstHz = 0;
        for (int k = 3; k < 400; k += 2)
            for (double rate : { internal, fs })
            {
                const double a = std::abs (k * f0 - rate * std::round (k * f0 / rate));
                if (k * f0 < 0.5 * fs || a > 18000.0) continue;
                const double nearest = std::abs (a - in0 * std::round (a / in0));
                if (nearest < 6.0) continue;    // would sit on a genuine loop sideband
                const double l = toneLevel (r.out, a, fs, from);
                if (l > worst) { worst = l; worstHz = a; }
            }
        const double db = 20 * std::log10 (worst / fund);
        check (db < -66, std::to_string (static_cast<int> (fs)) + " Hz: worst alias, found at " + std::to_string (static_cast<int> (worstHz)) + " Hz (dB)", db);
    }
}

static void stability()
{
    section ("Circuit stability");
    const double fs = 48000;
    uint32_t s = 42;
    auto rnd = [&s] { s = s * 1664525u + 1013904223u; return static_cast<double> (s >> 8) / 16777216.0; };
    double worst = 0;
    bool finite = true;
    GlitchEngine e;
    for (int trial = 0; trial < 60; ++trial)
    {
        e.prepare (trial % 3 == 0 ? 44100 : trial % 3 == 1 ? 48000 : 192000);
        std::vector<float> l (512), r (512);
        for (int b = 0; b < 40; ++b)
        {
            Params p;
            p.originalMode = false;
            p.glitch = rnd(); p.confusion = rnd(); p.lockUp = rnd();
            p.frequency = static_cast<Frequency> (static_cast<int> (rnd() * 10));
            p.routing = rnd() > 0.5 ? Routing::mix : Routing::vca;
            p.sensitivity = rnd(); p.tracking = rnd(); p.instability = rnd(); p.noise = rnd(); p.mix = rnd();
            p.width = rnd() > 0.5 ? rnd() : 0; p.shape = 2 * rnd() - 1; p.dynamics = rnd(); p.autoLevel = rnd() > 0.5;
            p.carrierHz = 20 + 2000 * rnd();
            e.setParams (p);
            for (size_t n = 0; n < 512; ++n)
            {
                const double kind = trial % 5;
                l[n] = static_cast<float> (kind == 0 ? 2 * rnd() - 1 : kind == 1 ? 0 : kind == 2 ? 1.0 : std::sin (0.01 * trial * static_cast<double> (n)));
                r[n] = -l[n];
            }
            e.process (l.data(), r.data(), 512);
            for (size_t n = 0; n < 512; ++n)
            {
                finite = finite && std::isfinite (l[n]) && std::isfinite (r[n]);
                worst = std::max ({ worst, std::abs (static_cast<double> (l[n])), std::abs (static_cast<double> (r[n])) });
            }
        }
    }
    check (finite, "random settings, noise, DC and silence: output stays finite", finite);
    check (worst < 10.0, "and bounded: full-scale noise, every boost at maximum (peak)", worst);

    e.prepare (fs);
    std::vector<float> bad (4800, std::numeric_limits<float>::quiet_NaN());
    bad[7] = std::numeric_limits<float>::infinity();
    e.process (bad.data(), nullptr, 4800);
    auto good = pluck (110, 1.0, fs);
    e.process (good.data(), nullptr, static_cast<int> (good.size()));
    check (std::isfinite (good.back()) && rms (good) > 0.01, "recovers after NaN/Inf input (rms)", rms (good));
}

static void glitchBehaviour()
{
    section ("Glitch and Confusion");
    const double fs = 48000;
    const auto x = pluck (110, 2.0, fs, Pickup::bridgeSingleCoil);
    auto wobble = [&] (double g)
    {
        const auto r = render (x, wetOnly (g), fs);
        double s = 0; int n = 0;
        for (size_t i = static_cast<size_t> (0.5 * fs / 16); i < r.hz.size(); ++i) { const double c = cents (std::max (r.hz[i], 1.0), 110); s += c * c; ++n; }
        return std::sqrt (s / n);
    };
    const double g0 = wobble (0), g3 = wobble (0.3), g6 = wobble (0.6), g10 = wobble (1);
    check (g3 > 1.3 * g0 && g6 > 1.3 * g3 && g10 > 1.3 * g6, "pitch error grows with Glitch (rms cents at full)", g10);

    double e0 = 0, e5 = 0, e10 = 0;
    for (double f : { 82.41, 110.0, 146.83, 196.0 })
    {
        const auto y = pluck (f, 2.0, fs, Pickup::bridgeSingleCoil);
        e0 += errorTime (render (y, wetOnly (0, 0), fs), f, fs, 0.4) / 4;
        e5 += errorTime (render (y, wetOnly (0, 0.5), fs), f, fs, 0.4) / 4;
        e10 += errorTime (render (y, wetOnly (0, 1), fs), f, fs, 0.4) / 4;
    }
    check (e0 < 0.02, "Confusion 0: share of time off pitch", e0);
    check (e10 > 0.4 && e10 >= e5, "Confusion 1: share of time off pitch", e10);

    const auto a = render (x, wetOnly (0.7, 0.6, 0.4), fs), b = render (x, wetOnly (0.7, 0.6, 0.4), fs);
    check (std::memcmp (a.out.data(), b.out.data(), a.out.size() * sizeof (float)) == 0, "same performance gives the same glitches (deterministic)", 1);

    const auto quiet = render (std::vector<float> (static_cast<size_t> (2 * fs), 0.0f), wetOnly (1, 1, 1), fs);
    const double db = 20 * std::log10 (rms (quiet.out) + 1e-12);
    check (db < -75, "no input, no glitches: silence in, level out (dB)", db);
}

static void lockUp()
{
    section ("Lock-Up");
    const double fs = 48000;
    auto x = pluck (110, 3.5, fs);      // long enough for the lock-up from the first pick to run out
    const auto y = pluck (196, 4.0, fs);
    x.insert (x.end(), y.begin(), y.end());
    double last = -1;
    bool grows = true;
    for (double l : { 0.0, 0.3, 0.6, 1.0 })
    {
        const auto r = render (x, wetOnly (0, 0, l), fs);
        double arrive = 4.0;
        for (size_t i = static_cast<size_t> (3.5 * fs / 16); i < r.hz.size(); ++i)
        {
            if (i + 60 >= r.hz.size()) break;
            double s = 0;
            for (size_t k = 0; k < 60; ++k) s += r.hz[i + k] / 60;
            if (std::abs (cents (s, 196)) < 60) { arrive = static_cast<double> (i) * 16 / fs - 3.5; break; }
        }
        grows = grows && arrive > last;
        last = arrive;
        std::printf ("        Lock-Up %.1f: old pitch held, new note reached after %.3f s\n", l, arrive);
    }
    check (grows && last > 0.8, "time stuck on the old pitch grows with Lock-Up (s at full)", last);

    const auto none = render (x, wetOnly (0, 0, 0), fs);
    int held = 0;
    for (bool h : none.held) held += h;
    check (held == 0, "never locks up at zero", held);

    auto tail = pluck (110, 0.5, fs);
    tail.resize (static_cast<size_t> (3 * fs), 0.0f);
    auto level = [&] (double l) { return rms (render (tail, wetOnly (0.3, 0, l), fs).out, static_cast<size_t> (1.0 * fs)); };
    check (level (0.8) > 20 * level (0), "sustains after the string stops (rms)", level (0.8));
}

static void inputResponse()
{
    section ("Input sensitivity, playing and pickups");
    const double fs = 48000;
    auto openShare = [&] (double peakDb, double sens)
    {
        auto p = wetOnly();
        p.sensitivity = sens;
        const auto r = render (pluck (110, 1.0, fs, Pickup::neckSingleCoil, std::pow (10.0, peakDb / 20)), p, fs);
        int n = 0;
        for (bool o : r.open) n += o;
        return static_cast<double> (n) / static_cast<double> (r.open.size());
    };
    check (openShare (-30, 0.5) > 0.9, "-30 dBFS note plays through (share of time)", openShare (-30, 0.5));
    check (openShare (-70, 0.5) < 0.05, "-70 dBFS stays quiet", openShare (-70, 0.5));
    check (openShare (-70, 1.0) > 0.5, "raising Sensitivity brings -70 dBFS in", openShare (-70, 1.0));

    // Different pickups on the same note must lead the comparator to different decisions.
    double lo = 1, hi = 0;
    const char* names[] { "bridge single coil", "neck single coil", "bridge humbucker", "neck humbucker", "active" };
    for (int i = 0; i < 5; ++i)
    {
        double e = 0;
        for (double f : { 82.41, 110.0, 146.83, 196.0, 246.94 })
            e += errorTime (render (pluck (f, 2.0, fs, static_cast<Pickup> (i), i == 4 ? 0.6 : i >= 2 ? 0.45 : 0.3), wetOnly (0, 0.3), fs), f, fs, 0.3) / 5;
        std::printf ("        Confusion 0.3, %-19s off pitch %4.1f %% of the time\n", names[i], 100 * e);
        lo = std::min (lo, e);
        hi = std::max (hi, e);
    }
    check (hi - lo > 0.2, "bridge and neck pickups are confused to different degrees (spread)", hi - lo);

    // Picking harder drives the input stage further into clipping.
    auto spectrumGap = [&] (double a, double b)
    {
        const auto ra = render (pluck (110, 1.5, fs, Pickup::bridgeSingleCoil, a), wetOnly (0.3, 0.55), fs);
        const auto rb = render (pluck (110, 1.5, fs, Pickup::bridgeSingleCoil, b), wetOnly (0.3, 0.55), fs);
        double d = 0;
        for (size_t i = 0; i < ra.hz.size(); ++i) d += std::abs (cents (std::max (1.0, ra.hz[i]), std::max (1.0, rb.hz[i])));
        return d / static_cast<double> (ra.hz.size());
    };
    check (spectrumGap (0.03, 0.6) > 30, "soft and hard picking differ (mean cents apart)", spectrumGap (0.03, 0.6));

    const auto muted = render (pluck (82.41, 1.0, fs, Pickup::bridgeHumbucker, 0.5, 1.0), wetOnly(), fs);
    int n = 0;
    for (bool o : muted.open) n += o;
    const double share = static_cast<double> (n) / static_cast<double> (muted.open.size());
    check (share > 0.1 && share < 0.7, "palm mute gives a short burst (share of 1 s)", share);

    auto chord = pluck (82.41, 1.5, fs), fifth = pluck (123.47, 1.5, fs);
    for (size_t i = 0; i < chord.size(); ++i) chord[i] = 0.5f * (chord[i] + fifth[i]);
    const auto rc = render (chord, wetOnly(), fs);
    const auto rn = render (pluck (82.41, 1.5, fs), wetOnly(), fs);
    double ac = 0, an = 0;
    for (size_t i = rc.activity.size() / 3; i < rc.activity.size(); ++i) { ac += rc.activity[i]; an += rn.activity[i]; }
    check (ac > 2 * an, "a power chord disturbs the loop more than a note (ratio)", ac / an);
}

static void clipping()
{
    section ("Level");
    const double fs = 48000;
    Params p;
    const auto r = render (pluck (110, 1.0, fs, Pickup::active, 1.0), p, fs);
    double peak = 0;
    for (float v : r.out) peak = std::max (peak, std::abs (static_cast<double> (v)));
    check (peak < 1.5, "full-scale input, original settings: output peak", peak);
    p.outputGainDb = -6;
    const auto r2 = render (pluck (110, 1.0, fs, Pickup::active, 1.0), p, fs);
    double peak2 = 0;
    for (float v : r2.out) peak2 = std::max (peak2, std::abs (static_cast<double> (v)));
    check (std::abs (peak2 / peak - 0.5012) < 0.02, "output gain is exact (ratio for -6 dB)", peak2 / peak);

    auto q = wetOnly (0.4);
    q.autoLevel = true;
    const auto x = pluck (110, 3.0, fs);
    const double err = 20 * std::log10 (rms (render (x, q, fs).out, 48000) / rms (x, 48000));
    check (std::abs (err) < 3.0, "auto level: wet against dry (dB)", err);
}

static void sampleRates()
{
    section ("Sample-rate independence");
    double refLevel = 0, refErr = 0;
    for (double fs : { 48000.0, 44100.0, 88200.0, 96000.0, 176400.0, 192000.0 })
    {
        const auto x = pluck (110, 1.5, fs);
        auto p = wetOnly();
        p.frequency = Frequency::oct3;
        const auto r = render (x, p, fs);
        const double c = cents (meanHz (r, fs, 0.6, 1.4), 110);
        const double lvl = 20 * std::log10 (toneLevel (r.out, 880, fs, static_cast<size_t> (0.7 * fs), static_cast<size_t> (0.7 * fs)));
        const double err = errorTime (render (pluck (110, 2.0, fs, Pickup::bridgeSingleCoil), wetOnly (0, 0.8), fs), 110, fs, 0.4);
        if (fs == 48000.0) { refLevel = lvl; refErr = err; }
        const std::string n = std::to_string (static_cast<int> (fs)) + " Hz: ";
        check (std::abs (c) < 6, n + "tuning (cents)", c);
        check (std::abs (lvl - refLevel) < 0.5, n + "880 Hz level against 48 kHz (dB)", lvl - refLevel);
        check (std::abs (err - refErr) < 0.2, n + "confused share of time against 48 kHz", err - refErr);
    }
}

static void bufferSizes()
{
    section ("Buffer sizes");
    const double fs = 48000;
    const auto x = pluck (110, 1.0, fs);
    Params p;
    p.glitch = 0.6; p.confusion = 0.5; p.lockUp = 0.4;
    const auto ref = render (x, p, fs, 512);
    for (int b : { 1, 7, 32, 64, 441, 1024, 4096 })
    {
        const auto r = render (x, p, fs, b);
        const bool same = std::memcmp (r.out.data(), ref.out.data(), ref.out.size() * sizeof (float)) == 0;
        check (same, "block of " + std::to_string (b) + " is bit-identical to 512", same);
    }
}

static void smoothing()
{
    section ("Automation and latency");
    const double fs = 48000;
    GlitchEngine e;
    e.prepare (fs);
    auto p = wetOnly();
    p.mix = 0;
    e.setParams (p);
    std::vector<float> x (48000);
    for (size_t n = 0; n < x.size(); ++n) x[n] = static_cast<float> (0.5 * std::sin (2 * pi * 100 * static_cast<double> (n) / fs));
    auto y = x;
    for (int b = 0; b < 100; ++b)
    {
        p.outputGainDb = b % 2 ? -12 : 0;
        e.setParams (p);
        e.process (y.data() + b * 480, nullptr, 480);
    }
    double worst = 0;
    for (size_t n = 1000; n < y.size(); ++n) worst = std::max (worst, std::abs (static_cast<double> (y[n]) - y[n - 1]));
    check (worst < 0.05, "12 dB output jumps every 10 ms: largest sample step", worst);

    for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
    {
        auto q = wetOnly();
        q.mix = 0;
        std::vector<float> tone (static_cast<size_t> (rate / 2));
        for (size_t n = 0; n < tone.size(); ++n) tone[n] = static_cast<float> (0.5 * std::sin (2 * pi * 1000 * static_cast<double> (n) / rate));
        const auto r = render (tone, q, rate);
        double re = 0, im = 0;
        for (size_t n = tone.size() / 2; n < tone.size(); ++n)
        {
            const double a = 2 * pi * 1000 * static_cast<double> (n) / rate;
            re += r.out[n] * std::sin (a);
            im += r.out[n] * std::cos (a);
        }
        const double delay = -std::atan2 (im, re) / (2 * pi * 1000 / rate);
        GlitchEngine g;
        g.prepare (rate);
        check (std::abs (delay - g.latencySamples()) < 0.6, std::to_string (static_cast<int> (rate)) + " Hz: true delay matches the reported latency of "
               + std::to_string (g.latencySamples()) + " samples", delay);
    }
}

static void routingAndCarrier()
{
    section ("VCA route, carrier modes, stereo");
    const double fs = 48000;
    auto p = wetOnly();
    p.routing = Routing::vca;
    const auto x = pluck (110, 2.0, fs);
    const auto r = render (x, p, fs);
    // Chopping 110 Hz at 220 Hz makes a 330 Hz product; the pulses themselves must not leak through on their own.
    std::vector<float> silent = x;
    for (size_t n = static_cast<size_t> (fs); n < silent.size(); ++n) silent[n] = 0;
    const double after = 20 * std::log10 (rms (render (silent, p, fs).out, static_cast<size_t> (1.2 * fs)) + 1e-12);
    check (rms (r.out, 24000) > 0.2 * rms (x, 24000), "chopped guitar is present (rms)", rms (r.out, 24000));
    check (after < -75, "VCA passes nothing without guitar (dB)", after);

    for (int m = 6; m < 10; ++m)
    {
        auto q = wetOnly();
        q.frequency = static_cast<Frequency> (m);
        q.carrierHz = 83;
        const auto c = render (x, q, fs);
        double lo = 1e9, hi = 0;
        for (size_t i = static_cast<size_t> (0.5 * fs / 16); i + 30 < c.hz.size(); i += 30)
        {
            double s = 0;
            for (size_t k = 0; k < 30; ++k) s += c.hz[i + k] / 30;
            lo = std::min (lo, s); hi = std::max (hi, s);
        }
        check (cents (hi, lo) > 40, std::string ("mode ") + static_cast<char> ('A' + m - 6) + ": pitch wander range (cents)", cents (hi, lo));
    }

    auto stereoDiff = [&] (double width)
    {
        GlitchEngine e;
        e.prepare (fs);
        auto q = wetOnly (0.5, 0.4);
        q.width = width;
        e.setParams (q);
        auto l = x, rr = x;
        e.process (l.data(), rr.data(), static_cast<int> (l.size()));
        double d = 0;
        for (size_t n = 0; n < l.size(); ++n) d += std::abs (static_cast<double> (l[n]) - rr[n]);
        return d / static_cast<double> (l.size());
    };
    check (stereoDiff (0) < 1e-4, "width 0: both sides carry the same pulses (mean difference)", stereoDiff (0));
    check (stereoDiff (1) > 0.01, "width 1: sides differ", stereoDiff (1));
}

static void originalMode()
{
    section ("Original Mode");
    const double fs = 48000;
    const auto x = pluck (110, 1.0, fs);
    Params a, b;
    a.glitch = b.glitch = 0.5;
    b.mix = 1; b.sensitivity = 0.1; b.tracking = 1; b.instability = 1; b.noise = 1; b.width = 1; b.shape = -1; b.dynamics = 1; b.autoLevel = true;
    const auto ra = render (x, a, fs), rb = render (x, b, fs);
    const bool same = std::memcmp (ra.out.data(), rb.out.data(), ra.out.size() * sizeof (float)) == 0;
    check (same, "advanced settings have no effect at all", same);

    // Outside Original Mode every control has to change the sound.
    auto base = a;
    base.originalMode = false;
    const auto r0 = render (x, base, fs);
    auto moves = [&] (const char* name, auto set)
    {
        auto p = base;
        set (p);
        const auto r = render (x, p, fs);
        double d = 0;
        for (size_t n = 0; n < x.size(); ++n) d += std::pow (static_cast<double> (r.out[n]) - r0.out[n], 2);
        d = 10 * std::log10 (d / static_cast<double> (x.size()) + 1e-20);
        check (d > -80, std::string (name) + " does something (difference, dB)", d);
    };
    moves ("mix",         [] (Params& p) { p.mix = 0.8; });
    moves ("sensitivity", [] (Params& p) { p.sensitivity = 0.0; });
    moves ("tracking",    [] (Params& p) { p.tracking = 0.9; });
    moves ("instability", [] (Params& p) { p.instability = 1; });
    moves ("noise",       [] (Params& p) { p.noise = 1; });
    moves ("shape",       [] (Params& p) { p.shape = -0.6; });
    moves ("dynamics",    [] (Params& p) { p.dynamics = 1; });
    moves ("auto level",  [] (Params& p) { p.autoLevel = true; });
    moves ("input gain",  [] (Params& p) { p.inputGainDb = 6; });
}

static void cpu()
{
    section ("CPU (one core of this machine)");
    for (double fs : { 48000.0, 192000.0 })
    {
        auto l = pluck (110, 4.0, fs), r = l;
        GlitchEngine e;
        e.prepare (fs);
        auto p = wetOnly (0.7, 0.7, 0.5);
        p.width = 1;
        p.frequency = Frequency::oct6;
        e.setParams (p);
        const auto t0 = std::chrono::steady_clock::now();
        for (size_t n = 0; n + 128 <= l.size(); n += 128) e.process (l.data() + n, r.data() + n, 128);
        const double pc = 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 4.0;
        check (pc < 25, std::to_string (static_cast<int> (fs)) + " Hz, worst case stereo with two circuits (%)", pc);
    }
}

int main()
{
    const ScopedFlushToZero ftz;
    frequencyTracking();
    octaveAccuracy();
    antiAliasing();
    stability();
    glitchBehaviour();
    lockUp();
    inputResponse();
    clipping();
    sampleRates();
    bufferSizes();
    smoothing();
    routingAndCarrier();
    originalMode();
    cpu();
    return finish();
}
