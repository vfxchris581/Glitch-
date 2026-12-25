// Offline renderer: runs a WAV file through the engine without a host.
//   pllglitch-render in.wav out.wav [glitch=0.4 confusion=0.2 lockup=0.1 freq=1..6|A..D route=mix|vca
//                                    mix= sens= track= instab= noise= width= shape= dyn= carrier= ingain= outgain=
//                                    auto=0|1 original=0|1 block=
//                                    chop=0|1 chopdiv=0..13 choprate=Hz (free) pattern=0..11 depth= gate= chopshape= swing=
//                                    plate=0|1 decay=s predelay=ms damping= diffusion= platemod= platewidth=
//                                    platesend= chopsend= platelevel= bpm=
//                                    curve=<destination 0..7>,<shape 0..12>,<seconds> (up to four)]
#include "../src/dsp/EffectChain.h"
#include "../src/dsp/Denormals.h"
#include "Wav.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

int main (int argc, char** argv)
{
    if (argc < 3) { std::fprintf (stderr, "usage: %s in.wav out.wav [name=value ...]\n", argv[0]); return 1; }
    Wav in;
    if (! in.read (argv[1])) { std::fprintf (stderr, "cannot read %s\n", argv[1]); return 1; }

    pllglitch::ChainParams c;
    auto& p = c.pedal;
    pllglitch::Transport transport { true, 120.0, 0.0 };
    std::vector<int> shapes;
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
        else if (k == "chop")      c.chop.on = v != 0;
        else if (k == "chopdiv")   c.chop.division = static_cast<int> (v);
        else if (k == "choprate")  { c.chop.rateHz = v; c.chop.sync = false; }
        else if (k == "pattern")   c.chop.pattern = static_cast<int> (v);
        else if (k == "depth")     c.chop.depth = v;
        else if (k == "gate")      c.chop.gate = v;
        else if (k == "chopshape") c.chop.shape = v;
        else if (k == "swing")     c.chop.swing = v;
        else if (k == "plate")     c.plateOn = v != 0;
        else if (k == "decay")     c.plate.decaySeconds = v;
        else if (k == "predelay")  c.plate.preDelayMs = v;
        else if (k == "damping")   c.plate.damping = v;
        else if (k == "diffusion") c.plate.diffusion = v;
        else if (k == "platemod")  c.plate.modulation = v;
        else if (k == "platewidth") c.plate.width = v;
        else if (k == "platesend") c.plateSend = v;
        else if (k == "chopsend")  c.chopSend = v;
        else if (k == "platelevel") c.plateLevel = v;
        else if (k == "bpm")       transport.bpm = v;
        else if (k == "curve" && shapes.size() < pllglitch::numCurves)
        {
            int destination = 0, shape = 0;
            double seconds = 2;
            if (std::sscanf (s.c_str(), "%d,%d,%lf", &destination, &shape, &seconds) != 3 || destination < 0 || destination >= pllglitch::numDestinations)
            { std::fprintf (stderr, "expected curve=destination,shape,seconds\n"); return 1; }
            auto& q = c.curves[shapes.size()];
            q.on = true;
            q.sync = false;
            q.destination = static_cast<pllglitch::Destination> (destination);
            q.seconds = seconds;
            shapes.push_back (shape);
        }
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
    if (in.ch.size() == 1 && c.plateOn) in.ch.push_back (in.ch[0]);     // the plate is stereo
    auto chain = std::make_unique<pllglitch::EffectChain>();
    auto& e = *chain;
    e.prepare (in.sampleRate);
    for (size_t i = 0; i < shapes.size(); ++i) e.setCurve (static_cast<int> (i), pllglitch::Curve::shape (shapes[i]));
    e.setParams (c);
    const auto t0 = std::chrono::steady_clock::now();
    const int total = static_cast<int> (in.ch[0].size());
    for (int n = 0; n < total; n += block)
    {
        transport.ppq = n / in.sampleRate * transport.bpm / 60.0;
        e.process (in.ch[0].data() + n, in.ch.size() > 1 ? in.ch[1].data() + n : nullptr, std::min (block, total - n), nullptr, transport);
    }
    const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    std::printf ("%.1f s of audio, %.2f%% of one core\n", total / in.sampleRate, 100.0 * secs * in.sampleRate / total);
    if (! in.write (argv[2])) { std::fprintf (stderr, "cannot write %s\n", argv[2]); return 1; }
    return 0;
}
