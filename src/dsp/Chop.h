// Rhythmic gate. A 16-step pattern sets how loud each step is; Gate, Shape, Swing and Smooth set what a step looks
// like. Locked to the host the position comes straight from the song position, so it cannot drift and a render always
// chops in the same place. Every level change goes through a two-pole smoother: hard-sounding, but never a click.
#pragma once
#include <array>

namespace pllglitch
{
constexpr int chopSteps = 16;
constexpr int numChopPatterns = 12;             // built in; index 12 is the player's own
using ChopPattern = std::array<float, chopSteps>;

struct ChopDivision { const char* name; double beats; };
constexpr int numChopDivisions = 14;
extern const ChopDivision chopDivisions[numChopDivisions];          // longest step first
struct NamedPattern { const char* name; ChopPattern steps; };
extern const NamedPattern chopPatterns[numChopPatterns];

struct ChopParams
{
    bool   on = false;
    bool   sync = true;
    double rateHz = 8.0;        // steps per second when free
    int    division = 6;        // step length when synced
    double depth = 1.0;
    double gate = 0.5;          // part of the step that sounds
    double shape = 0.0;         // -1 plucked .. 0 square .. 1 swelling
    double swing = 0.0;         // 0 straight .. 1 off-steps at three quarters
    double smooth = 0.15;       // 0..1 -> 0.5 .. 40 ms
    int    pattern = 0;
    ChopPattern custom {};
};

class Chop
{
public:
    void prepare (double sampleRate);
    void reset();
    void update (const ChopParams&, double bpm);       // once per control tick

    double next() noexcept;                             // free running
    double at (double songBeats) noexcept;              // locked to the host

    double presence() const noexcept { return amount; } // 0 off .. 1 on, faded
    int step() const noexcept { return current; }
    double beatsPerStep() const noexcept { return stepBeats; }

private:
    double render (double position) noexcept;

    double fs = 48000.0;
    ChopParams p;
    const float* levels = nullptr;
    double position = 0.0, increment = 0.0, stepBeats = 0.5, swingPoint = 0.5, exponent = 0.0;
    double s1 = 1.0, s2 = 1.0, coef = 0.1;
    double amount = 0.0, depth = 1.0, fade = 0.01;
    int current = 0;
    bool primed = false;
};
} // namespace pllglitch
