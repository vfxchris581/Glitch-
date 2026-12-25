#include "PlateReverb.h"
#include <algorithm>
#include <cmath>

namespace pllglitch
{
static constexpr double pi = 3.14159265358979323846;
static constexpr double referenceRate = 29761.0;        // the paper's rate, which its delay lengths are given at
static constexpr double maxExcursion = 14.0;            // reference samples, about 0.5 ms

void PlateReverb::Line::allocate (int samples, int extra)
{
    length = std::max (1, samples);
    int size = 1;
    while (size < length + extra + 4) size *= 2;
    data.assign (static_cast<size_t> (size), 0.0f);
    mask = size - 1;
    at = 0;
}

double PlateReverb::Line::readCubic (double back) const noexcept
{
    const int i = static_cast<int> (back);
    const double f = back - i;
    const double a = tap (i - 1), b = tap (i), c = tap (i + 1), d = tap (i + 2);
    return b + 0.5 * f * (c - a + f * (2.0 * a - 5.0 * b + 4.0 * c - d + f * (3.0 * (b - c) + d - a)));
}

int PlateReverb::scaled (double n) const { return static_cast<int> (std::lround (n * fs / referenceRate)); }

void PlateReverb::prepare (double sampleRate)
{
    fs = sampleRate;
    preDelay.allocate (static_cast<int> (maxPreDelayMs * 0.001 * fs) + 1, 0);
    const double in[4] { 142, 107, 379, 277 };
    for (int i = 0; i < 4; ++i) input[i].allocate (scaled (in[i]), 0);

    const double lengths[2][4] { { 672, 4453, 1800, 3720 }, { 908, 4217, 2656, 3163 } };
    for (int h = 0; h < 2; ++h)
    {
        half[h].modulated.allocate (scaled (lengths[h][0]), scaled (maxExcursion) + 4);
        half[h].first.allocate (scaled (lengths[h][1]), 0);
        half[h].diffuser.allocate (scaled (lengths[h][2]), 0);
        half[h].second.allocate (scaled (lengths[h][3]), 0);
    }
    // Table 2 of the paper. Three taps from the far half and four mixed ones, in the order process() reads them.
    const double taps[2][7] { { 266, 2974, 1913, 1996, 1990, 187, 1066 }, { 353, 3627, 1228, 2673, 2111, 335, 121 } };
    for (int h = 0; h < 2; ++h) for (int t = 0; t < 7; ++t) half[h].taps[t] = std::max (1, scaled (taps[h][t]));

    hpCoef = std::exp (-2.0 * pi * 70.0 / fs);
    glide = 1.0 - std::exp (-1.0 / (0.03 * fs));
    preStep = 1.0 / (0.03 * fs);
    lfoStep = 2.0 * pi * 0.83 / fs;
    clear();
}

void PlateReverb::clear()
{
    preDelay.clear();
    for (auto& l : input) l.clear();
    for (auto& h : half) { h.modulated.clear(); h.first.clear(); h.diffuser.clear(); h.second.clear(); h.lowpass = 0.0; }
    hp = hpX = lfo = 0.0;
    primed = false;
}

void PlateReverb::update (const PlateParams& p)
{
    // The tank applies `decay` four times per trip round both halves.
    const double trip = (672 + 4453 + 1800 + 3720 + 908 + 4217 + 2656 + 3163) / referenceRate;
    decayTo = std::pow (10.0, -3.0 * (trip / 4.0) / std::max (0.1, p.decaySeconds));
    dampTo = 1.0 - std::exp (-2.0 * pi * std::min (18000.0 * std::pow (0.055, p.damping), 0.45 * fs) / fs);

    // 0.9 gives the paper's coefficients.
    const double d = p.diffusion / 0.9;
    g1To = 0.75 * d;
    g2To = 0.625 * d;
    g3To = 0.70 * std::min (1.0, d);
    g4To = 0.50 * std::min (1.0, d);
    depthTo = p.modulation * maxExcursion * fs / referenceRate;
    sideTo = p.width;
    // A longer tail piles up more energy. Hold the loudness roughly constant so Decay is not a volume knob.
    makeupTo = 0.85 * std::sqrt ((1.0 - decayTo * decayTo) / 0.35);

    const int pre = std::clamp (static_cast<int> (std::lround (p.preDelayMs * 0.001 * fs)), 0, static_cast<int> (maxPreDelayMs * 0.001 * fs));
    if (! primed)
    {
        decay = decayTo; damp = dampTo; g1 = g1To; g2 = g2To; g3 = g3To; g4 = g4To; depth = depthTo; side = sideTo; makeup = makeupTo;
        preNow = preNext = pre;
        preFade = 1.0;
        primed = true;
    }
    else if (preFade >= 1.0 && pre != preNext) { preNow = preNext; preNext = pre; preFade = 0.0; }
}

double PlateReverb::tank (Half& h, double x, double excursion) noexcept
{
    const double d = h.modulated.readCubic (h.modulated.length + excursion), v = x + g3 * d;
    h.modulated.write (v);
    x = d - g3 * v;

    const double y = h.first.read();
    h.first.write (x);
    h.lowpass += damp * (y - h.lowpass);
    x = allpass (h.diffuser, h.lowpass * decay, g4);
    h.second.write (x);
    return x;
}

void PlateReverb::process (double in, double& left, double& right) noexcept
{
    auto follow = [this] (double& a, double to) { a += glide * (to - a); };
    follow (decay, decayTo); follow (damp, dampTo); follow (g1, g1To); follow (g2, g2To); follow (g3, g3To); follow (g4, g4To);
    follow (depth, depthTo); follow (side, sideTo); follow (makeup, makeupTo);

    hp = hpCoef * (hp + in - hpX);
    hpX = in;
    preDelay.write (hp);
    double x = preDelay.tap (preNext + 1);
    if (preFade < 1.0)
    {
        x = preFade * x + (1.0 - preFade) * preDelay.tap (preNow + 1);
        preFade = std::min (1.0, preFade + preStep);
    }

    x = allpass (input[0], x, g1);
    x = allpass (input[1], x, g1);
    x = allpass (input[2], x, g2);
    x = allpass (input[3], x, g2);

    lfo += lfoStep;
    if (lfo > 2.0 * pi) lfo -= 2.0 * pi;
    const double fromLeft = half[0].second.read(), fromRight = half[1].second.read();
    tank (half[0], x + decay * fromRight, depth * (0.5 + 0.5 * std::sin (lfo)));
    tank (half[1], x + decay * fromLeft,  depth * (0.5 + 0.5 * std::cos (lfo)));

    const auto& a = half[0];
    const auto& b = half[1];
    const double l = b.first.tap (a.taps[0]) + b.first.tap (a.taps[1]) - b.diffuser.tap (a.taps[2]) + b.second.tap (a.taps[3])
                   - a.first.tap (a.taps[4]) - a.diffuser.tap (a.taps[5]) - a.second.tap (a.taps[6]);
    const double r = a.first.tap (b.taps[0]) + a.first.tap (b.taps[1]) - a.diffuser.tap (b.taps[2]) + a.second.tap (b.taps[3])
                   - b.first.tap (b.taps[4]) - b.diffuser.tap (b.taps[5]) - b.second.tap (b.taps[6]);

    const double mid = 0.5 * (l + r) * makeup, s = 0.5 * (l - r) * makeup * side;
    left = mid + s;
    right = mid - s;
}
} // namespace pllglitch
