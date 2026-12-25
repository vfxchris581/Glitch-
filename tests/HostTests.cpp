// Loads the finished .vst3 the way a DAW does, through the VST3 interface, and plays a song to it.
//   pllglitch-host-tests "path/PLL Glitch.vst3"
#include "../src/dsp/EffectChain.h"
#include "TestSupport.h"
#include <juce_audio_processors/juce_audio_processors.h>

using test::check;
using test::section;

struct Song : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setPpqPosition (ppq);
        p.setTimeInSamples (samples);
        p.setTimeInSeconds (static_cast<double> (samples) / 48000.0);
        p.setIsPlaying (playing);
        return p;
    }
    double bpm = 120, ppq = 0;
    juce::int64 samples = 0;
    bool playing = true;
};

static juce::AudioProcessorParameter* named (juce::AudioPluginInstance& p, const juce::String& name)
{
    for (auto* q : p.getParameters()) if (q->getName (64) == name) return q;
    check (false, "parameter not offered to the host: " + name.toStdString(), 0);
    return p.getParameters()[0];
}

static std::vector<float> play (juce::AudioPluginInstance& p, Song& song, const std::vector<float>& in, double start, int block = 480)
{
    std::vector<float> out (in.size());
    juce::MidiBuffer midi;
    const int channels = juce::jmax (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels());
    for (int at = 0; at < static_cast<int> (in.size()); at += block)
    {
        const int n = juce::jmin (block, static_cast<int> (in.size()) - at);
        song.samples = at;
        song.ppq = start + at / 48000.0 * song.bpm / 60.0;
        juce::AudioBuffer<float> b (channels, n);
        b.clear();
        for (int c = 0; c < juce::jmin (2, channels); ++c) b.copyFrom (c, 0, in.data() + at, n);
        p.processBlock (b, midi);
        std::copy_n (b.getReadPointer (0), n, out.begin() + at);
    }
    return out;
}

static double level (const std::vector<float>& x, double from, double to)
{
    double s = 0;
    for (size_t n = static_cast<size_t> (from * 48000); n < static_cast<size_t> (to * 48000); ++n) s += static_cast<double> (x[n]) * x[n];
    return std::sqrt (s / ((to - from) * 48000));
}

int main (int argc, char** argv)
{
    if (argc < 2) { std::fprintf (stderr, "usage: %s plugin.vst3\n", argv[0]); return 2; }
    const juce::ScopedJuceInitialiser_GUI gui;
    juce::VST3PluginFormat format;

    section ("Loading");
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1])).getFullPathName());
    check (found.size() == 1, "the bundle offers one plugin", found.size());
    if (found.isEmpty()) return test::finish();
    std::printf ("        %s %s by %s\n", found[0]->name.toRawUTF8(), found[0]->version.toRawUTF8(), found[0]->manufacturerName.toRawUTF8());

    Song song;
    auto make = [&]
    {
        juce::String error;
        auto p = format.createInstanceFromDescription (*found[0], 48000, 480, error);
        if (p == nullptr) { std::printf ("%s\n", error.toRawUTF8()); return p; }
        p->setPlayHead (&song);
        p->setRateAndBufferSizeDetails (48000, 480);
        p->prepareToPlay (48000, 480);
        return p;
    };
    auto p = make();
    check (p != nullptr, "instance created", p != nullptr);
    if (p == nullptr) return test::finish();
    check (p->getLatencySamples() == 5, "latency reported (samples)", p->getLatencySamples());

    std::vector<float> tone (48000 * 4);
    for (size_t n = 0; n < tone.size(); ++n) tone[n] = static_cast<float> (0.3 * std::sin (2 * test::pi * 1000 * static_cast<double> (n) / 48000));

    section ("Chop and plate, driven by the host");
    named (*p, "Original Mode")->setValue (0);
    named (*p, "Mix")->setValue (0);
    named (*p, "Chop")->setValue (1);
    named (*p, "Chop Step")->setValue (3.0f / 13.0f);       // 1/4
    named (*p, "Chop Smooth")->setValue (0);
    play (*p, song, std::vector<float> (4800), 0);
    auto y = play (*p, song, tone, 8.5);                    // 120 bpm, starting on the off-beat: silent first
    check (level (y, 0.02, 0.24) < 0.001 && level (y, 0.27, 0.49) > 0.2 && level (y, 2.52, 2.74) < 0.001 && level (y, 2.77, 2.99) > 0.2, "chops stay on the song's beats (level on the beat)", level (y, 2.77, 2.99));
    named (*p, "Plate")->setValue (1);
    named (*p, "Chop Reverb Send")->setValue (1);
    named (*p, "Plate Level")->setValue (1);
    play (*p, song, std::vector<float> (4800), 0);
    y = play (*p, song, tone, 8.5);
    check (level (y, 2.6, 2.74) > 0.005, "with the send up, the gaps carry the plate's tail (level)", level (y, 2.6, 2.74));

    section ("Curves, driven by the host");
    auto c = make();
    named (*c, "Original Mode")->setValue (0);
    named (*c, "Mix")->setValue (1);
    named (*c, "Curve A")->setValue (1);
    named (*c, "Curve A Destination")->setValue (0);        // PLL reference; the default drawing is flat at half height
    const auto x = test::pluck (110, 4, 48000);
    y = play (*c, song, x, 0);
    const double drawn = pllglitch::referenceHzFor (0.5) * 2;
    double best = 0, at = 0;
    for (double k = -60; k <= 60; k += 2) { const double a = test::toneLevel (y, drawn * std::pow (2, k / 1200), 48000, 48000, 48000); if (a > best) { best = a; at = k; } }
    check (std::abs (at) <= 6 && best > 0.05, "the loop leaves the string and follows the drawing (cents off)", at);

    section ("Session recall");
    juce::MemoryBlock m;
    p->getStateInformation (m);
    auto q = make();
    q->setStateInformation (m.getData(), static_cast<int> (m.getSize()));
    // Deactivate first, as a DAW does, or the first instance would still be ringing from the test before.
    for (auto* i : { p.get(), q.get() }) { i->releaseResources(); i->prepareToPlay (48000, 480); }
    double worst = 0;
    const auto a = play (*p, song, tone, 4), b = play (*q, song, tone, 4);
    for (size_t n = 0; n < a.size(); ++n) worst = std::max (worst, std::abs (static_cast<double> (a[n]) - b[n]));
    check (worst < 1e-5, "a second instance with the saved state sounds the same (largest difference)", worst);

    section ("Editor");
    for (int i = 0; i < 3; ++i)
    {
        std::unique_ptr<juce::AudioProcessorEditor> e (p->createEditorAndMakeActive());
        if (i == 0) check (e != nullptr && e->getWidth() >= 672, "opens (width)", e != nullptr ? e->getWidth() : 0);
    }
    return test::finish();
}
