// Runs real guitar DI recordings through the engine and measures how the loop tracks them, against an independent
// pitch detector (YIN, de Cheveigne & Kawahara 2002) that shares no code with the engine.
//   pllglitch-di-report take1.wav take2.wav ...
// Exit code 1 if the all-zero setting mistracks or the knobs stop degrading tracking.
#include "TestSupport.h"
#include "../src/dsp/Denormals.h"
#include "../tools/Wav.h"

using namespace pllglitch;
using namespace test;

struct Note { double hz = 0; bool single = false; };

static std::vector<Note> detect (const std::vector<float>& x, double fs, size_t hop)
{
    const size_t window = static_cast<size_t> (0.04 * fs), maxLag = static_cast<size_t> (fs / 38), minLag = static_cast<size_t> (fs / 1400);
    std::vector<Note> notes;
    std::vector<double> d (maxLag + 1);
    for (size_t at = 0; at < x.size(); at += hop)
    {
        Note note;
        const size_t half = (window + maxLag) / 2;
        if (at >= half && at + half + 1 < x.size())
        {
            const float* s = x.data() + (at - half);
            double energy = 0, sum = 0;
            for (size_t i = 0; i < window; ++i) energy += static_cast<double> (s[i]) * s[i];
            if (std::sqrt (energy / static_cast<double> (window)) > 0.004)
            {
                size_t pick = 0;
                for (size_t lag = 1; lag <= maxLag; ++lag)
                {
                    double e = 0;
                    for (size_t i = 0; i < window; i += 2) { const double q = static_cast<double> (s[i]) - s[i + lag]; e += q * q; }
                    sum += e;
                    d[lag] = sum > 0 ? e * static_cast<double> (lag) / sum : 1;
                    if (lag > minLag && d[lag - 1] < 0.1 && d[lag] > d[lag - 1]) { pick = lag - 1; break; }
                }
                if (pick > 0)
                {
                    const double a = d[pick - 1], b = d[pick], c = d[pick + 1];
                    note.hz = fs / (static_cast<double> (pick) + 0.5 * (a - c) / (a - 2 * b + c + 1e-12));
                    // A chord repeats at a frequency nobody is playing. Call it a single note only if that
                    // frequency is really present.
                    const std::vector<float> seg (s, s + 2 * half);
                    double top = 0;
                    for (int k = 1; k <= 6; ++k) top = std::max (top, toneLevel (seg, note.hz * k, fs));
                    note.single = toneLevel (seg, note.hz, fs) > 0.125 * top;
                }
            }
        }
        notes.push_back (note);
    }
    return notes;
}

int main (int argc, char** argv)
{
    if (argc < 2) { std::fprintf (stderr, "usage: %s take.wav ...\n", argv[0]); return 2; }
    const ScopedFlushToZero ftz;
    for (int a = 1; a < argc; ++a)
    {
        Wav w;
        if (! w.read (argv[a])) { std::fprintf (stderr, "cannot read %s\n", argv[a]); return 2; }
        auto& x = w.ch[0];
        x.resize (std::min (x.size(), static_cast<size_t> (60 * w.sampleRate)));
        const size_t blocks = 40, hop = blocks * 16;
        const auto notes = detect (x, w.sampleRate, hop);

        // Sustained: the same single note for the previous 200 ms.
        std::vector<size_t> steady;
        const size_t back = static_cast<size_t> (0.2 * w.sampleRate / static_cast<double> (hop));
        for (size_t i = back; i < notes.size(); ++i)
        {
            bool ok = notes[i].single;
            for (size_t k = 1; ok && k <= back; ++k) ok = notes[i - k].single && std::abs (cents (notes[i].hz, notes[i - k].hz)) < 60;
            if (ok) steady.push_back (i);
        }
        section (argv[a]);
        std::printf ("        %.0f s at %.0f Hz, %.1f s of sustained single notes\n", static_cast<double> (x.size()) / w.sampleRate, w.sampleRate,
                     static_cast<double> (steady.size() * hop) / w.sampleRate);
        if (steady.size() < 50) { std::printf ("        too few single notes to judge\n"); continue; }

        auto onPitch = [&] (double g, double c, double l)
        {
            const auto r = render (x, wetOnly (g, c, l), w.sampleRate);
            size_t good = 0;
            for (size_t i : steady)
            {
                double s = 0;
                size_t n = 0;
                for (size_t k = i * blocks - blocks / 2; k < i * blocks + blocks / 2 && k < r.hz.size(); ++k) { s += r.hz[k]; ++n; }
                if (n > 0 && std::abs (cents (std::max (1.0, s / static_cast<double> (n)), notes[i].hz)) < 50) ++good;
            }
            const double pc = 100.0 * static_cast<double> (good) / static_cast<double> (steady.size());
            std::printf ("        Glitch %.2f  Confusion %.2f  Lock-Up %.2f   on pitch %5.1f %% of the time\n", g, c, l, pc);
            return pc;
        };
        const double zero = onPitch (0, 0, 0);
        onPitch (0.5, 0, 0);
        const double g = onPitch (1, 0, 0);
        onPitch (0, 0.25, 0);
        onPitch (0, 0.5, 0);
        const double c = onPitch (0, 1, 0);
        const double l = onPitch (0, 0, 1);
        onPitch (0.5, 0.5, 0.5);
        check (zero > 75, "all knobs at zero: steady octave (%)", zero);
        check (g < 0.6 * zero && c < 0.6 * zero && l < 0.9 * zero, "each knob at full takes the circuit off the note (worst case, %)", std::max ({ g, c, l }));
    }
    return finish();
}
