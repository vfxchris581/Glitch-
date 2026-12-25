#include "Chop.h"
#include <algorithm>
#include <cmath>

namespace pllglitch
{
const ChopDivision chopDivisions[numChopDivisions]
{
    { "1/1", 4.0 }, { "1/2", 2.0 }, { "1/4.", 1.5 }, { "1/4", 1.0 }, { "1/8.", 0.75 }, { "1/4T", 2.0 / 3.0 }, { "1/8", 0.5 },
    { "1/16.", 0.375 }, { "1/8T", 1.0 / 3.0 }, { "1/16", 0.25 }, { "1/16T", 1.0 / 6.0 }, { "1/32", 0.125 }, { "1/32T", 1.0 / 12.0 }, { "1/64", 0.0625 }
};

const NamedPattern chopPatterns[numChopPatterns]
{
    { "Every Step",   { 1, 1, 1, 1,  1, 1, 1, 1,  1, 1, 1, 1,  1, 1, 1, 1 } },
    { "Every Other",  { 1, 0, 1, 0,  1, 0, 1, 0,  1, 0, 1, 0,  1, 0, 1, 0 } },
    { "Off Beat",     { 0, 0, 1, 1,  0, 0, 1, 1,  0, 0, 1, 1,  0, 0, 1, 1 } },
    { "Gallop",       { 1, 0, 1, 1,  1, 0, 1, 1,  1, 0, 1, 1,  1, 0, 1, 1 } },
    { "Reverse Gallop", { 1, 1, 1, 0,  1, 1, 1, 0,  1, 1, 1, 0,  1, 1, 1, 0 } },
    { "Three Three Two", { 1, 0, 0, 1,  0, 0, 1, 0,  1, 0, 0, 1,  0, 0, 1, 0 } },
    { "Five Over",    { 1, 0, 0, 0,  0, 1, 0, 0,  0, 0, 1, 0,  0, 0, 0, 1 } },
    { "Accents",      { 1, 0.35f, 0.6f, 0.35f,  1, 0.35f, 0.6f, 0.35f,  1, 0.35f, 0.6f, 0.35f,  1, 0.35f, 0.6f, 0.35f } },
    { "Breakdown",    { 1, 0, 0, 1,  1, 0, 1, 0,  0, 1, 0, 0,  1, 1, 0, 0 } },
    { "Machine Gun",  { 1, 1, 1, 1,  1, 1, 0, 0,  1, 1, 1, 1,  0, 0, 0, 0 } },
    { "Build",        { 0.1f, 0.15f, 0.2f, 0.26f,  0.32f, 0.38f, 0.44f, 0.5f,  0.56f, 0.62f, 0.68f, 0.74f,  0.8f, 0.87f, 0.94f, 1 } },
    { "Stutter End",  { 1, 1, 1, 1,  1, 1, 1, 1,  1, 0, 1, 0,  1, 0, 1, 0 } },
};

void Chop::prepare (double sampleRate)
{
    fs = sampleRate;
    fade = 1.0 - std::exp (-1.0 / (0.005 * fs));
    reset();
}

void Chop::reset()
{
    position = 0.0;
    s1 = s2 = 1.0;
    amount = 0.0;
    current = 0;
    primed = false;
}

void Chop::update (const ChopParams& np, double bpm)
{
    p = np;
    p.pattern = std::clamp (p.pattern, 0, numChopPatterns);
    levels = p.pattern < numChopPatterns ? chopPatterns[p.pattern].steps.data() : p.custom.data();
    stepBeats = chopDivisions[std::clamp (p.division, 0, numChopDivisions - 1)].beats;
    increment = (p.sync ? bpm / 60.0 / stepBeats : p.rateHz) / fs;
    swingPoint = 0.5 + 0.25 * p.swing;
    exponent = 4.0 * std::abs (p.shape);
    // Two equal poles: the 10-90 % time is about 3.4 time constants.
    const double seconds = 0.0005 * std::pow (80.0, p.smooth);
    coef = 1.0 - std::exp (-3.4 / (seconds * fs));
    if (! primed) { amount = p.on ? 1.0 : 0.0; depth = p.depth; primed = true; }
}

double Chop::next() noexcept
{
    const double g = render (position);
    position += increment;
    if (position >= chopSteps) position -= chopSteps;
    return g;
}

double Chop::at (double songBeats) noexcept
{
    position = songBeats / stepBeats;
    position -= chopSteps * std::floor (position / chopSteps);
    return render (position);
}

double Chop::render (double pos) noexcept
{
    const double pair = std::floor (pos * 0.5), q = pos * 0.5 - pair;
    const bool off = q >= swingPoint;
    const double u = off ? (q - swingPoint) / (1.0 - swingPoint) : q / swingPoint;
    current = (static_cast<int> (pair) * 2 + (off ? 1 : 0)) % chopSteps;

    double g = 0.0;
    if (u < p.gate || p.gate >= 1.0)
    {
        const double v = std::min (1.0, u / std::max (p.gate, 1.0e-3));
        g = levels[current];
        if (exponent > 0.0) g *= std::pow (p.shape < 0.0 ? 1.0 - v : v, exponent);
    }
    s1 += coef * (g - s1);
    s2 += coef * (s1 - s2);
    amount += fade * ((p.on ? 1.0 : 0.0) - amount);
    depth += fade * (p.depth - depth);
    if (! p.on && amount < 1.0e-5) amount = 0.0;
    return 1.0 - amount * depth * (1.0 - s2);
}
} // namespace pllglitch
