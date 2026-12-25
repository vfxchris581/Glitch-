#include "CurvePlayer.h"
#include <algorithm>
#include <cmath>

namespace pllglitch
{
const CurveLength curveLengths[numCurveLengths]
{
    { "1/16", 0.25 }, { "1/8", 0.5 }, { "1/4", 1.0 }, { "1/2", 2.0 }, { "3/4", 3.0 }, { "1 bar", 4.0 }, { "2 bars", 8.0 }, { "4 bars", 16.0 }, { "8 bars", 32.0 }, { "16 bars", 64.0 }
};

double CurvePlayer::tick (const CurveParams& p, const Transport& t, int samples, bool picked, bool started) noexcept
{
    const double beats = curveLengths[std::clamp (p.length, 0, numCurveLengths - 1)].beats;
    const double span = p.direction == Direction::pingPong ? 2.0 : 1.0;     // there and back is two passes

    if (p.loop)
    {
        if (started && ! p.sync) phase = 0.0;
        if (p.sync && t.playing) phase = t.ppq / beats;
        phase -= span * std::floor (phase / span);
    }
    else if (picked || started) phase = 0.0;

    x = phase > 1.0 ? 2.0 - phase : phase;
    if (p.direction == Direction::reverse) x = 1.0 - x;

    const auto& table = exchange.read();
    const double at = std::clamp (x, 0.0, 1.0) * curveTableSize;
    const int i = std::min (static_cast<int> (at), curveTableSize - 1);
    const double a = static_cast<double> (table[static_cast<size_t> (i)]), b = static_cast<double> (table[static_cast<size_t> (i) + 1]);

    phase += p.sync ? samples * t.bpm / (60.0 * fs * beats) : samples / (fs * std::max (0.01, p.seconds));
    if (! p.loop && phase >= span) phase = span;
    return a + (at - i) * (b - a);
}
} // namespace pllglitch
