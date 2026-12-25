// Plate reverb: Dattorro's figure-eight tank ("Effect Design, Part 1", J. Audio Eng. Soc. 45, 1997), rescaled to the
// host rate, with cubic interpolation in the modulated all-passes so that modulation does not dull the tail, and a
// decay control calibrated in seconds. Output is the return only; the caller adds it to the signal.
#pragma once
#include <algorithm>
#include <cstddef>
#include <vector>

namespace pllglitch
{
struct PlateParams
{
    double decaySeconds = 2.4;      // time to fall 60 dB
    double preDelayMs = 12.0;       // 0..250
    double damping = 0.35;          // 0..1, how much faster the top dies
    double diffusion = 0.9;         // 0..1, how quickly echoes blur together
    double modulation = 0.3;        // 0..1
    double width = 1.0;             // 0 mono .. 1 full .. 1.5 wide
};

class PlateReverb
{
public:
    static constexpr double maxPreDelayMs = 250.0;

    void prepare (double sampleRate);       // allocates
    void clear();
    void update (const PlateParams&);       // once per control tick
    void process (double in, double& left, double& right) noexcept;

private:
    struct Line
    {
        std::vector<float> data;
        int mask = 0, at = 0, length = 1;

        void allocate (int samples, int extra);
        void clear() { std::fill (data.begin(), data.end(), 0.0f); }
        void write (double x) noexcept { data[static_cast<size_t> (at)] = static_cast<float> (x); at = (at + 1) & mask; }
        double tap (int back) const noexcept { return data[static_cast<size_t> ((at - back) & mask)]; }
        double read() const noexcept { return tap (length); }
        double readCubic (double back) const noexcept;
    };

    static double allpass (Line& l, double x, double g) noexcept
    {
        const double d = l.read(), v = x - g * d;
        l.write (v);
        return d + g * v;
    }

    struct Half
    {
        Line modulated, first, diffuser, second;
        double lowpass = 0.0;
        int taps[7] {};
    };

    double tank (Half&, double x, double excursion) noexcept;
    int scaled (double referenceSamples) const;

    double fs = 48000.0;
    Line preDelay, input[4];
    Half half[2];
    double hp = 0, hpX = 0, hpCoef = 0;
    double decay = 0.5, damp = 0.5, g1 = 0.75, g2 = 0.625, g3 = 0.7, g4 = 0.5, depth = 0, side = 1, makeup = 1;
    double decayTo = 0.5, dampTo = 0.5, g1To = 0.75, g2To = 0.625, g3To = 0.7, g4To = 0.5, depthTo = 0, sideTo = 1, makeupTo = 1;
    double lfo = 0.0, lfoStep = 0.0, glide = 0.0;
    int preNow = 0, preNext = 0;
    double preFade = 1.0, preStep = 0.0;
    bool primed = false;
};
} // namespace pllglitch
