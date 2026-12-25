// Offline renderer: runs a WAV file through the engine without a host.
//   pllglitch-render in.wav out.wav [glitch=0.4 confusion=0.2 lockup=0.1 freq=1..6|A..D route=mix|vca
//                                    mix= sens= track= instab= noise= width= shape= dyn= carrier= ingain= outgain=
//                                    auto=0|1 original=0|1 block=]
#include "../src/dsp/GlitchEngine.h"
#include "../src/dsp/Denormals.h"
#include "Wav.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

int main (int argc, char** argv)
{
    if (argc < 3) { std::fprintf (stderr, "usage: %s in.wav out.wav [name=value ...]\n", argv[0]); return 1; }
    Wav in;
    if (! in.read (argv[1])) { std::fprintf (stderr, "cannot read %s\n", argv[1]); return 1; }

    pllglitch::Params p;
    int block = 512;
    for (int i = 3; i < argc; ++i)
    {
        const char* eq = std::strchr (argv[i], '=');
        if (eq == nullptr) { std::fprintf (stderr, "expected name=value: %s\n", argv[i]); return 1; }
        const std::string arg (argv[i]), k = arg.substr (0, static_cast<size_t> (eq - argv[i])), s (eq + 1);
        const double v = std::atof (s.c_str());
        if      (k == "glitch")    p.glitch = v;
        else if (k == "confusion") p.confusion = v;
        else if (k == "lockup")    p.lockUp = v;
        else if (k == "freq" && s.size() == 1 && s[0] >= '1' && s[0] <= '6') p.frequency = static_cast<pllglitch::Frequency> (s[0] - '1');
        else if (k == "freq" && s.size() == 1 && s[0] >= 'A' && s[0] <= 'D') p.frequency = static_cast<pllglitch::Frequency> (6 + s[0] - 'A');
        else if (k == "route")     p.routing = s == "vca" ? pllglitch::Routing::vca : pllglitch::Routing::mix;
        else if (k == "carrier")   p.carrierHz = v;
        else if (k == "ingain")    p.inputGainDb = v;
        else if (k == "outgain")   p.outputGainDb = v;
        else if (k == "original")  p.originalMode = v != 0;
        else if (k == "block")     block = std::max (1, std::atoi (s.c_str()));
        else
        {
            p.originalMode = false;
            if      (k == "mix")    p.mix = v;
            else if (k == "sens")   p.sensitivity = v;
            else if (k == "track")  p.tracking = v;
            else if (k == "instab") p.instability = v;
            else if (k == "noise")  p.noise = v;
            else if (k == "width")  p.width = v;
            else if (k == "shape")  p.shape = v;
            else if (k == "dyn")    p.dynamics = v;
            else if (k == "auto")   p.autoLevel = v != 0;
            else { std::fprintf (stderr, "unknown setting: %s\n", argv[i]); return 1; }
        }
    }

    const pllglitch::ScopedFlushToZero ftz;
    pllglitch::GlitchEngine e;
    e.prepare (in.sampleRate);
    e.setParams (p);
    const auto t0 = std::chrono::steady_clock::now();
    const int total = static_cast<int> (in.ch[0].size());
    for (int n = 0; n < total; n += block)
        e.process (in.ch[0].data() + n, in.ch.size() > 1 ? in.ch[1].data() + n : nullptr, std::min (block, total - n));
    const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    std::printf ("%.1f s of audio, %.2f%% of one core\n", total / in.sampleRate, 100.0 * secs * in.sampleRate / total);
    if (! in.write (argv[2])) { std::fprintf (stderr, "cannot write %s\n", argv[2]); return 1; }
    return 0;
}
