// Plugin-level tests: the real processor, presets, state, automation, MIDI and editor, without a host.
//   pllglitch-plugin-tests [take.wav ...] [--screenshot out.png]
#include "../src/plugin/PluginEditor.h"
#include "../tools/Wav.h"
#include "TestSupport.h"

JUCE_BEGIN_IGNORE_WARNINGS_GCC_LIKE ("-Wfloat-equal")

using test::check;
using test::section;
using juce::String;

static void playPrepare (PllGlitchProcessor& p, double fs = 48000, int block = 512, int channels = 2)
{
    const auto set = channels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
    auto layout = p.getBusesLayout();
    layout.inputBuses.getReference (0) = set;
    layout.outputBuses.getReference (0) = set;
    p.setBusesLayout (layout);
    p.setRateAndBufferSizeDetails (fs, block);
    p.prepareToPlay (fs, block);
}

static std::vector<float> play (PllGlitchProcessor& p, const std::vector<float>& in, int block = 512, std::function<void (int)> each = {})
{
    std::vector<float> out (in.size());
    juce::MidiBuffer midi;
    const int channels = p.getMainBusNumInputChannels();
    for (int at = 0, b = 0; at < static_cast<int> (in.size()); at += block, ++b)
    {
        const int n = juce::jmin (block, static_cast<int> (in.size()) - at);
        juce::AudioBuffer<float> buffer (p.getTotalNumInputChannels(), n);
        buffer.clear();
        for (int c = 0; c < channels; ++c) buffer.copyFrom (c, 0, in.data() + at, n);
        if (each) each (b);
        p.processBlock (buffer, midi);
        std::copy_n (buffer.getReadPointer (0), n, out.begin() + at);
    }
    return out;
}

static void set (PllGlitchProcessor& p, const char* id, float v) { auto* q = p.state.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
static float get (PllGlitchProcessor& p, const char* id) { return p.state.getRawParameterValue (id)->load(); }

int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI gui;
    const double fs = 48000;
    const auto note = test::pluck (110, 2.0, fs);
    juce::StringArray files (argv + 1, argc - 1);
    String shot;
    if (const int i = files.indexOf ("--screenshot"); i >= 0) { shot = files[i + 1]; files.removeRange (i, 2); }

    section ("Instantiation");
    {
        for (int i = 0; i < 20; ++i)
        {
            PllGlitchProcessor p;
            std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
            playPrepare (p);
            play (p, std::vector<float> (2048, 0.1f));
        }
        check (true, "20 instances with editors created and destroyed", 20);
        PllGlitchProcessor p;
        for (int ch : { 1, 2 }) { playPrepare (p, fs, 512, ch); check (test::rms (play (p, note)) > 0.01, String (ch).toStdString() + " channel(s) in and out (rms)", test::rms (play (p, note))); }
        check (p.getLatencySamples() == 5, "latency reported to the host at 48 kHz (samples)", p.getLatencySamples());
    }

    section ("Bypass");
    {
        PllGlitchProcessor p;
        playPrepare (p);
        set (p, ids::bypass, 1);
        play (p, note);
        const auto y = play (p, note);
        double worst = 0;
        for (size_t n = 5; n < y.size(); ++n) worst = std::max (worst, std::abs (static_cast<double> (y[n]) - note[n - 5]));
        check (worst == 0.0, "bypassed output is the input, delayed by the latency (largest difference)", worst);

        const auto sine = [&] { std::vector<float> s (48000); for (size_t n = 0; n < s.size(); ++n) s[n] = static_cast<float> (0.3 * std::sin (2 * test::pi * 100 * static_cast<double> (n) / fs)); return s; }();
        set (p, ids::originalMode, 0);
        set (p, ids::mix, 0);
        const auto t = play (p, sine, 480, [&] (int b) { set (p, ids::bypass, static_cast<float> ((b / 5) % 2)); });
        double step = 0;
        for (size_t n = 7200; n < t.size(); ++n) step      /* once the mix knob's own smoothing is over */ = std::max (step, std::abs (static_cast<double> (t[n]) - t[n - 1]));
        check (step < 0.006, "toggling bypass while playing: largest step in a 100 Hz sine", step);
    }

    section ("Automation");
    {
        PllGlitchProcessor p;
        playPrepare (p);
        bool finite = true;
        for (auto* param : p.getParameters())
        {
            const auto y = play (p, note, 256, [&] (int b) { param->setValueNotifyingHost (0.5f + 0.5f * std::sin (0.3f * static_cast<float> (b))); });
            for (float v : y) finite = finite && std::isfinite (v) && std::abs (v) < 40.0f;
            param->setValueNotifyingHost (param->getDefaultValue());
        }
        check (finite, "every parameter swept while playing: output stays sane", static_cast<double> (p.getParameters().size()));
    }

    section ("State");
    {
        PllGlitchProcessor a, b;
        juce::Random r (7);
        for (auto* param : a.getParameters()) param->setValueNotifyingHost (r.nextFloat());
        a.midi.assign (74, a.state.getParameter (ids::glitch)->getParameterIndex());
        a.presets.setCurrentName ("Session");
        juce::MemoryBlock m;
        a.getStateInformation (m);
        b.setStateInformation (m.getData(), static_cast<int> (m.getSize()));
        double worst = 0;
        for (int i = 0; i < a.getParameters().size(); ++i) worst = std::max (worst, [&] { auto* q = dynamic_cast<juce::RangedAudioParameter*> (a.getParameters()[i]); return std::abs (static_cast<double> (q->convertFrom0to1 (q->getValue())) - q->convertFrom0to1 (b.getParameters()[i]->getValue())) / juce::jmax (1.0, static_cast<double> (std::abs (q->convertFrom0to1 (q->getValue())))); }());
        check (worst < 1e-5, "every parameter restored (largest difference)", worst);
        check (b.midi.ccFor (b.state.getParameter (ids::glitch)->getParameterIndex()) == 74 && b.presets.currentName() == "Session", "MIDI map and preset name restored", 1);
        const char junk[] = "not a state";
        b.setStateInformation (junk, sizeof junk);
        b.setStateInformation (nullptr, 0);
        check (b.presets.currentName() == "Session", "garbage state is ignored", 1);

        set (a, ids::originalMode, 0);
        set (a, ids::bypass, 0);
        a.getStateInformation (m);
        b.setStateInformation (m.getData(), static_cast<int> (m.getSize()));
        playPrepare (a);
        playPrepare (b);
        check (play (a, note) == play (b, note), "a restored session renders identically", 1);
    }

    section ("Presets");
    {
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("pllglitch-test-" + String::toHexString (juce::Random::getSystemRandom().nextInt()));
        PllGlitchProcessor p;
        PresetManager pm (p.state, folder);
        set (p, ids::glitch, 0.37f);
        set (p, ids::carrier, 333.0f);
        set (p, ids::frequency, 8);
        set (p, ids::inputGain, 5);
        check (pm.saveUser ("My: preset/1"), "saved with characters a file system refuses", 1);
        const auto names = pm.userNames();
        pm.loadFactory (0);
        check (get (p, ids::glitch) == 0.0f, "factory preset replaces settings", get (p, ids::glitch));
        check (names.size() == 1 && pm.loadUser (names[0]), "user preset found and loaded", names.size());
        check (std::abs (get (p, ids::glitch) - 0.37f) < 1e-4f && std::abs (get (p, ids::carrier) - 333.0f) < 0.1f && get (p, ids::frequency) == 8.0f, "values come back (carrier Hz)", get (p, ids::carrier));
        check (std::abs (get (p, ids::inputGain) - 5.0f) < 1e-3f, "presets leave Input Gain alone (dB)", get (p, ids::inputGain));
        folder.getChildFile (String ("Broken") + PresetManager::fileExtension).replaceWithText ("<nonsense");
        check (! pm.loadUser ("Broken") && ! pm.loadUser ("Missing"), "broken and missing files are refused", 1);
        folder.deleteRecursively();
    }

    section ("Undo and redo");
    {
        PllGlitchProcessor p;
        auto* g = p.state.getParameter (ids::glitch);
        g->beginChangeGesture(); g->setValueNotifyingHost (0.4f); g->setValueNotifyingHost (0.6f); g->endChangeGesture();
        g->setValueNotifyingHost (0.7f);            // automation: no gesture
        p.history.remember(); p.presets.loadFactory (3);
        p.history.undo();
        const float afterPreset = g->getValue();
        p.history.undo();
        const float afterKnob = g->getValue();
        p.history.redo();
        check (std::abs (afterPreset - 0.7f) < 1e-5f && afterKnob == 0.0f && std::abs (g->getValue() - 0.7f) < 1e-5f && ! p.history.canUndo() == false, "preset, then knob gesture, then redo", g->getValue());
    }

    section ("MIDI");
    {
        PllGlitchProcessor p;
        playPrepare (p);
        const int confusion = p.state.getParameter (ids::confusion)->getParameterIndex();
        auto send = [&p] (int cc, int value)
        {
            juce::AudioBuffer<float> b (p.getTotalNumInputChannels(), 64);
            b.clear();
            juce::MidiBuffer m (juce::MidiMessage::controllerEvent (3, cc, value));
            p.processBlock (b, m);
            p.midi.applyPending();
        };
        send (21, 127);
        check (get (p, ids::confusion) == 0.0f, "unmapped CC does nothing", get (p, ids::confusion));
        p.midi.learn (confusion);
        send (21, 127);
        check (p.midi.ccFor (confusion) == 21 && get (p, ids::confusion) == 1.0f, "learned from the first CC that moves", p.midi.ccFor (confusion));
        send (21, 64);
        check (std::abs (get (p, ids::confusion) - 64.0f / 127.0f) < 1e-4f, "then follows it", get (p, ids::confusion));
        p.setNonRealtime (true);
        juce::AudioBuffer<float> b (p.getTotalNumInputChannels(), 64);
        b.clear();
        juce::MidiBuffer m (juce::MidiMessage::controllerEvent (1, 21, 0));
        p.processBlock (b, m);
        check (get (p, ids::confusion) == 0.0f, "offline render applies CCs inside the block", get (p, ids::confusion));
    }

    section ("Factory presets on audio");
    {
        std::vector<std::pair<String, std::vector<float>>> takes { { "synthetic riff", {} } };
        for (double f : { 82.41, 110.0, 98.0, 164.81, 246.94, 146.83 }) { const auto x = test::pluck (f, 0.7, fs, test::Pickup::bridgeHumbucker); takes[0].second.insert (takes[0].second.end(), x.begin(), x.end()); }
        double rate = fs;
        for (auto& f : files)
        {
            Wav w;
            if (! w.read (f.toStdString())) { check (false, "read " + f.toStdString(), 0); continue; }
            w.ch[0].resize (std::min (w.ch[0].size(), static_cast<size_t> (30 * w.sampleRate)));
            takes.push_back ({ juce::File::getCurrentWorkingDirectory().getChildFile (f).getFileName(), w.ch[0] });
            rate = w.sampleRate;
        }
        for (size_t i = 0; i < takes.size(); ++i)
        {
            std::printf ("        %s\n", takes[i].first.toRawUTF8());
            const auto& x = takes[i].second;
            std::vector<std::vector<float>> all;
            PllGlitchProcessor p;
            const auto names = p.presets.factoryNames();
            for (int k = 0; k < names.size(); ++k)
            {
                p.presets.loadFactory (k);
                playPrepare (p, i == 0 ? fs : rate);
                all.push_back (play (p, x));
                double peak = 0;
                for (float v : all.back()) peak = std::max (peak, std::abs (static_cast<double> (v)));
                const double level = 20 * std::log10 (test::rms (all.back()) / test::rms (x));
                check (level > -6 && level < 12 && peak < 2.0, names[k].toStdString() + ": level against dry (dB)", level);
            }
            double closest = 1e9;
            for (size_t a = 0; a < all.size(); ++a)
                for (size_t b = a + 1; b < all.size(); ++b)
                {
                    double d = 0;
                    for (size_t n = 0; n < x.size(); ++n) d += std::pow (static_cast<double> (all[a][n]) - all[b][n], 2);
                    closest = std::min (closest, 10 * std::log10 (d / static_cast<double> (x.size())) - 20 * std::log10 (test::rms (x)));
                }
            check (closest > -20, "no two presets are the same (closest pair, dB against dry)", closest);
        }
    }

    if (shot.isNotEmpty())
    {
        PllGlitchProcessor p;
        if (const char* k = std::getenv ("PLLGLITCH_SHOT_PRESET")) p.presets.loadFactory (std::atoi (k));
        playPrepare (p);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        auto x = test::pluck (110, 1.6, fs);
        for (double f : { 146.83, 220.0, 329.63 }) { const auto y = test::pluck (f, 1.2, fs); x.insert (x.end(), y.begin(), y.end()); }
        auto* timer = dynamic_cast<juce::Timer*> (e.get());
        play (p, x, 1600, [timer] (int) { if (timer != nullptr) timer->timerCallback(); });
        const auto image = e->createComponentSnapshot (e->getLocalBounds(), true, 1.5f);
        juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile (shot);
        out.deleteFile();
        juce::FileOutputStream s (out);
        juce::PNGImageFormat().writeImageToStream (image, s);
    }
    return test::finish();
}

JUCE_END_IGNORE_WARNINGS_GCC_LIKE
