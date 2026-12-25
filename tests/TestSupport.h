#pragma once
#include "../src/dsp/GlitchEngine.h"
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace test
{
inline int failures = 0, checks = 0;

inline void check (bool ok, const std::string& what, double value)
{
    ++checks;
    if (! ok) ++failures;
    std::printf ("  %s  %-74s %.4g\n", ok ? "ok  " : "FAIL", what.c_str(), value);
}
inline void section (const char* name) { std::printf ("%s\n", name); }
inline int finish()
{
    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

constexpr double pi = 3.14159265358979323846;
inline double cents (double f, double ref) { return 1200.0 * std::log2 (f / ref); }

enum class Pickup { bridgeSingleCoil, neckSingleCoil, bridgeHumbucker, neckHumbucker, active };

// Plucked string as seen by a pickup: decaying stretched partials, a comb from the pickup position (two combs for a
// humbucker's coils) and the coil's resonant low-pass. Synthetic, and labelled so: real DI is used separately.
inline std::vector<float> pluck (double hz, double seconds, double fs, Pickup pk = Pickup::neckSingleCoil,
                                 double peak = 0.35, double muting = 0.0)
{
    const bool bridge = pk == Pickup::bridgeSingleCoil || pk == Pickup::bridgeHumbucker || pk == Pickup::active;
    const bool humbucker = pk == Pickup::bridgeHumbucker || pk == Pickup::neckHumbucker;
    const double position = bridge ? 0.06 : 0.24;
    const double fr = pk == Pickup::active ? 9000.0 : humbucker ? 2600.0 : 5500.0;
    const double q = pk == Pickup::active ? 0.7 : humbucker ? 1.6 : 2.6;

    std::vector<double> x (static_cast<size_t> (seconds * fs), 0.0);
    for (int k = 1; k <= 40; ++k)
    {
        const double f = hz * k * std::sqrt (1.0 + 0.00006 * k * k);
        if (f > 0.45 * fs || f > 12000.0) break;
        const double u = f / fr;
        double a = std::sin (pi * k * 0.13) / k * std::sin (pi * k * position);
        if (humbucker) a *= std::cos (pi * k * 0.014);
        a /= std::sqrt ((1 - u * u) * (1 - u * u) + u * u / (q * q));
        const double tau = (muting > 0.0 ? 0.09 / muting : 2.2) / (1.0 + 0.12 * k);
        for (size_t n = 0; n < x.size(); ++n)
        {
            const double t = static_cast<double> (n) / fs;
            x[n] += a * std::sin (2 * pi * f * t + 0.7 * k) * std::exp (-t / tau) * (1.0 - std::exp (-t / 0.0015));
        }
    }
    double m = 0.0;
    for (double v : x) m = std::max (m, std::abs (v));
    std::vector<float> out (x.size());
    for (size_t n = 0; n < x.size(); ++n) out[n] = static_cast<float> (x[n] / m * peak);
    return out;
}

// Amplitude of one frequency, Hann windowed.
inline double toneLevel (const std::vector<float>& x, double hz, double fs, size_t from = 0, size_t count = 0)
{
    if (count == 0) count = x.size() - from;
    double re = 0, im = 0, sum = 0;
    for (size_t n = 0; n < count; ++n)
    {
        const double w = 0.5 - 0.5 * std::cos (2 * pi * static_cast<double> (n) / static_cast<double> (count));
        const double p = 2 * pi * hz * static_cast<double> (n) / fs;
        re += w * x[from + n] * std::cos (p);
        im += w * x[from + n] * std::sin (p);
        sum += w;
    }
    return 2.0 * std::sqrt (re * re + im * im) / sum;
}

inline double rms (const std::vector<float>& x, size_t from = 0)
{
    double s = 0;
    for (size_t n = from; n < x.size(); ++n) s += static_cast<double> (x[n]) * x[n];
    return std::sqrt (s / static_cast<double> (x.size() - from));
}

struct Run
{
    std::vector<float> out;
    std::vector<double> hz, activity;     // one value per 16 samples
    std::vector<bool> open, held;
};

inline Run render (const std::vector<float>& in, const pllglitch::Params& p, double fs, int block = 16)
{
    pllglitch::GlitchEngine e;
    e.prepare (fs);
    e.setParams (p);
    Run r;
    r.out = in;
    for (size_t n = 0; n < in.size(); n += static_cast<size_t> (block))
    {
        e.process (r.out.data() + n, nullptr, static_cast<int> (std::min (static_cast<size_t> (block), in.size() - n)));
        const auto t = e.telemetry();
        r.hz.push_back (t.trackedHz);
        r.activity.push_back (t.errorActivity);
        r.open.push_back (t.gateOpen);
        r.held.push_back (t.held);
    }
    return r;
}

inline pllglitch::Params wetOnly (double glitch = 0, double confusion = 0, double lockUp = 0)
{
    pllglitch::Params p;
    p.originalMode = false;
    p.mix = 1.0;
    p.glitch = glitch;
    p.confusion = confusion;
    p.lockUp = lockUp;
    return p;
}
} // namespace test
