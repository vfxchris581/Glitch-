// Plugin-level tests: the real processor, presets, state, automation, MIDI and editor, without a host.
//   pllglitch-plugin-tests [take.wav ...] [--screenshot out.png]
#include "../src/plugin/PluginEditor.h"
#include "../tools/Wav.h"
#include "TestSupport.h"

JUCE_BEGIN_IGNORE_WARNINGS_GCC_LIKE ("-Wfloat-equal")

#include <cstdlib>
#include <new>

// Counts heap use on this thread while processBlock runs.
static thread_local bool watching = false;
static thread_local int allocations = 0;
#if defined (__GNUC__) && ! defined (__clang__)
 #pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif
void* operator new (std::size_t n) { if (watching) ++allocations; if (void* p = std::malloc (n > 0 ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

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
        watching = true;
        p.processBlock (buffer, midi);
        watching = false;
        std::copy_n (buffer.getReadPointer (0), n, out.begin() + at);
    }
    return out;
}

static void set (PllGlitchProcessor& p, const char* id, float v) { auto* q = p.state.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
static float get (PllGlitchProcessor& p, const char* id) { return p.state.getRawParameterValue (id)->load(); }

struct Song : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setPpqPosition (ppq);
        p.setIsPlaying (playing);
        return p;
    }
    double bpm = 120, ppq = 0;
    bool playing = true;
};

template <typename Type>
static Type* find (juce::Component& c)
{
    if (auto* t = dynamic_cast<Type*> (&c)) return t;
    for (auto* child : c.getChildren()) if (auto* t = find<Type> (*child)) return t;
    return nullptr;
}

static juce::MouseEvent mouse (juce::Component& c, juce::Point<float> at, juce::Point<float> down, int clicks = 1, int extra = 0)
{
    return { juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | extra), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
             &c, &c, juce::Time::getCurrentTime(), down, juce::Time::getCurrentTime(), clicks, at != down };
}

static void drag (juce::Component& c, const std::vector<juce::Point<float>>& path, int extra = 0)
{
    c.mouseDown (mouse (c, path.front(), path.front(), 1, extra));
    for (size_t i = 1; i < path.size(); ++i) c.mouseDrag (mouse (c, path[i], path.front(), 1, extra));
    c.mouseUp (mouse (c, path.back(), path.front(), 1, extra));
}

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
        for (int i = 0; i < pllglitch::numCurves; ++i) { auto c = pllglitch::Curve::shape (i + 4); c.draw ({ { 0.2, 0.1 }, { 0.3, 0.77 }, { 0.55, 0.4 } }); a.curves.setCurve (i, c); }
        for (int i = 0; i < 16; ++i) a.curves.setStep (i, static_cast<float> (i % 5) / 4.0f);
        a.midi.assign (74, a.state.getParameter (ids::glitch)->getParameterIndex());
        a.presets.setCurrentName ("Session");
        juce::MemoryBlock m;
        a.getStateInformation (m);
        b.setStateInformation (m.getData(), static_cast<int> (m.getSize()));
        double worst = 0;
        for (int i = 0; i < a.getParameters().size(); ++i) worst = std::max (worst, [&] { auto* q = dynamic_cast<juce::RangedAudioParameter*> (a.getParameters()[i]); return std::abs (static_cast<double> (q->convertFrom0to1 (q->getValue())) - q->convertFrom0to1 (b.getParameters()[i]->getValue())) / juce::jmax (1.0, static_cast<double> (std::abs (q->convertFrom0to1 (q->getValue())))); }());
        check (worst < 1e-5, "every parameter restored (largest difference)", worst);
        check (b.midi.ccFor (b.state.getParameter (ids::glitch)->getParameterIndex()) == 74 && b.presets.currentName() == "Session", "MIDI map and preset name restored", 1);
        check (a.curves.contents() == b.curves.contents(), "four drawn curves and the custom pattern restored", 1);

        // A 0.9 session knows nothing about the newer controls. Open one in an instance where they are all in use.
        {
            juce::XmlElement old ("PLLGLITCH_STATE");
            old.setAttribute ("version", 1);
            for (auto id : { ids::glitch, ids::confusion })
            {
                auto* e = old.createNewChildElement ("PARAM");
                e->setAttribute ("id", id);
                e->setAttribute ("value", 0.4);
            }
            juce::MemoryBlock o;
            juce::AudioProcessor::copyXmlToBinary (old, o);
            PllGlitchProcessor c, fresh;
            set (c, ids::chopOn, 1);
            set (c, ids::plateOn, 1);
            c.state.getParameter (ids::curve (0, ids::on))->setValueNotifyingHost (1);
            c.setStateInformation (o.getData(), static_cast<int> (o.getSize()));
            set (fresh, ids::glitch, 0.4f);
            set (fresh, ids::confusion, 0.4f);
            playPrepare (c);
            playPrepare (fresh);
            check (get (c, ids::chopOn) == 0.0f && play (c, note) == play (fresh, note), "a 0.9 session opens with the new sections off", 1);
        }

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
        PresetManager pm (p.state, p.curves, folder);
        set (p, ids::glitch, 0.37f);
        set (p, ids::carrier, 333.0f);
        set (p, ids::frequency, 8);
        set (p, ids::inputGain, 5);
        check (pm.saveUser ("My: preset/1"), "saved with characters a file system refuses", 1);
        const auto names = pm.userNames();
        auto drawn = pllglitch::Curve::shape (12);
        p.curves.setCurve (2, drawn);
        p.curves.setStep (3, 0.25f);
        const auto wanted = p.curves.contents();
        pm.saveUser ("My: preset/1");
        pm.loadFactory (0);
        check (! (p.curves.contents() == wanted), "factory preset resets the drawings", 1);
        check (get (p, ids::glitch) == 0.0f, "factory preset replaces settings", get (p, ids::glitch));
        check (names.size() == 1 && pm.loadUser (names[0]), "user preset found and loaded", names.size());
        check (std::abs (get (p, ids::glitch) - 0.37f) < 1e-4f && std::abs (get (p, ids::carrier) - 333.0f) < 0.1f && get (p, ids::frequency) == 8.0f, "values come back (carrier Hz)", get (p, ids::carrier));
        check (p.curves.contents() == wanted, "drawings and chop pattern come back", 1);
        check (std::abs (get (p, ids::inputGain) - 5.0f) < 1e-3f, "presets leave Input Gain alone (dB)", get (p, ids::inputGain));
        folder.getChildFile (String ("Broken") + PresetManager::fileExtension).replaceWithText ("<nonsense");
        check (! pm.loadUser ("Broken") && ! pm.loadUser ("Missing"), "broken and missing files are refused", 1);
        folder.deleteRecursively();
    }

    section ("Shape files");
    {
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("pllglitch-shapes-" + String::toHexString (juce::Random::getSystemRandom().nextInt()));
        const ShapeLibrary lib (folder);
        auto c = pllglitch::Curve::shape (11);
        c.draw ({ { 0.7, 0.9 }, { 0.1, 0.2 } });
        check (lib.save ("Wobble 1/2", c) && lib.names().size() == 1, "saved to the library", lib.names().size());
        const auto back = lib.load (lib.names()[0]);
        check (back && *back == c, "loads back node for node", static_cast<double> (c.nodes().size()));
        const auto file = folder.getChildFile ("elsewhere.pllcurve");
        check (ShapeLibrary::exportTo (file, c) && ShapeLibrary::importFrom (file) == c, "export and import", 1);
        int refused = 0;
        for (auto text : { "", "<PLLGLITCH_CURVE nodes=''/>", "<PLLGLITCH_CURVE nodes='1 2 3'/>", "<PLLGLITCH_CURVE nodes='0 0 0 0 0 0;1 x 0 0 0 0'/>", "<OTHER nodes='0 0 0 0 0 0;1 1 0 0 0 0'/>", "not xml" })
        {
            file.replaceWithText (text);
            refused += ! ShapeLibrary::importFrom (file).has_value();
        }
        String many;
        for (int i = 0; i < 5000; ++i) many << "0.5 0.5 0 0 0 0;";
        file.replaceWithText ("<PLLGLITCH_CURVE nodes='" + many + "'/>");
        refused += ! ShapeLibrary::importFrom (file).has_value();
        check (refused == 7, "seven broken files refused", refused);
        folder.deleteRecursively();
    }

    section ("Drawing in the editor");
    {
        PllGlitchProcessor p;
        playPrepare (p);
        set (p, ids::originalMode, 0);
        set (p, ids::mix, 1);
        for (auto [what, v] : { std::pair { ids::on, 1.0f }, std::pair { ids::sync, 0.0f }, std::pair { ids::seconds, 2.0f } })
        { auto* q = p.state.getParameter (ids::curve (0, what)); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        auto& canvas = *find<CurveEditor> (*e);
        auto at = [&canvas] (double x, double y) { return canvas.toScreen (x, y); };
        const auto flat = play (p, note);

        std::vector<juce::Point<float>> stroke;
        for (int i = 0; i <= 40; ++i) stroke.push_back (at (0.1 + 0.02 * i, 0.5 + 0.4 * std::sin (0.2 * i)));
        drag (canvas, stroke);
        double worst = 0;
        for (int i = 1; i < 40; ++i) worst = std::max (worst, std::abs (p.curves.curve (0).evaluate (0.1 + 0.02 * i) - (0.5 + 0.4 * std::sin (0.2 * i))));
        check (worst < 0.02, "freehand stroke with the mouse ends up in the curve (worst error)", worst);
        playPrepare (p);
        const auto drawn = play (p, note);
        double difference = 0;
        for (size_t n = 0; n < note.size(); ++n) difference += std::pow (static_cast<double> (drawn[n]) - flat[n], 2);
        check (difference / static_cast<double> (note.size()) > 1e-4, "and is heard (mean square change)", difference / static_cast<double> (note.size()));
        p.history.undo();
        check (p.curves.curve (0) == pllglitch::Curve(), "one undo removes the whole stroke", 1);
        p.history.redo();
        check (! (p.curves.curve (0) == pllglitch::Curve()), "redo brings it back", 1);

        canvas.replace (pllglitch::Curve::shape (1));
        canvas.setTool (CurveEditor::Tool::bezier);
        drag (canvas, { at (0.5, 0.9), at (0.52, 0.9), at (0.6, 0.9) });
        auto c = p.curves.curve (0);
        check (c.nodes().size() == 3 && std::abs (c.nodes()[1].y - 0.9) < 0.01 && std::abs (c.nodes()[1].outX - 0.1) < 0.01 && std::abs (c.nodes()[1].inX + 0.1) < 0.01, "Bezier: click sets a point, drag pulls both handles", c.nodes()[1].outX);

        canvas.setTool (CurveEditor::Tool::points);
        drag (canvas, { at (0.5, 0.9), at (0.4, 0.5), at (0.3, 0.2) });
        c = p.curves.curve (0);
        check (std::abs (c.nodes()[1].x - 0.3) < 0.01 && std::abs (c.nodes()[1].y - 0.2) < 0.01, "points: drag moves a point (x)", c.nodes()[1].x);
        canvas.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey));
        check (p.curves.curve (0).nodes().size() == 2, "Delete removes it (points left)", static_cast<double> (p.curves.curve (0).nodes().size()));
        canvas.mouseDoubleClick (mouse (canvas, at (0.25, 0.8), at (0.25, 0.8), 2));
        check (p.curves.curve (0).nodes().size() == 3, "double-click adds one", static_cast<double> (p.curves.curve (0).nodes().size()));

        canvas.setTool (CurveEditor::Tool::draw);
        canvas.setSnap (true);
        canvas.setColumns (8);
        canvas.replace ({});
        drag (canvas, { at (0.01, 0.52), at (0.99, 0.77) });     // one leap across all eight cells
        double off = 0;
        for (int k = 1; k < 8; ++k) off = std::max (off, std::abs (p.curves.curve (0).evaluate ((k + 0.5) / 8) - 37.0 / 48));
        check (off < 1e-6, "snap: a fast stroke fills every cell on a whole semitone (worst error)", off);

        const auto before = canvas.toCurve ({ 400, 100 });
        juce::MouseWheelDetails w {};
        w.deltaY = 0.5f;
        canvas.mouseWheelMove (mouse (canvas, { 400, 100 }, { 400, 100 }, 1, juce::ModifierKeys::ctrlModifier), w);
        check (std::abs (canvas.toCurve ({ 400, 100 }).x - before.x) < 1e-6 && canvas.toCurve ({ 500, 100 }).x - before.x < 0.9 * 100.0 / 754, "zoom keeps the point under the pointer", canvas.toCurve ({ 400, 100 }).x);
        canvas.showAll();

        auto& grid = *find<StepGrid> (*e);
        const float cell = static_cast<float> (grid.getWidth()) / 16.0f;
        drag (grid, { { 0.5f * cell, 5 } });
        check (get (p, ids::chopPattern) == static_cast<float> (pllglitch::numChopPatterns) && p.curves.step (0) == 0.0f && p.curves.step (1) == 1.0f, "clicking a step copies the pattern to Custom and switches it off", p.curves.step (0));
        drag (grid, { { 3.5f * cell, 40 }, { 3.5f * cell, 31 }, { 9.5f * cell, 31 } });
        check (std::abs (p.curves.step (6) - 0.5f) < 0.02f, "dragging sets levels across steps", p.curves.step (6));
    }

    section ("Host transport");
    {
        PllGlitchProcessor p;
        Song song;
        p.setPlayHead (&song);
        playPrepare (p);
        set (p, ids::originalMode, 0);
        set (p, ids::mix, 0);
        set (p, ids::chopOn, 1);
        set (p, ids::chopDivision, 3);      // quarter notes
        set (p, ids::chopSmooth, 0);
        std::vector<float> tone (static_cast<size_t> (4 * fs));
        for (size_t n = 0; n < tone.size(); ++n) tone[n] = static_cast<float> (0.3 * std::sin (2 * test::pi * 1000 * static_cast<double> (n) / fs));
        song.bpm = 90;
        const double start = 17.4;
        const auto y = play (p, tone, 441, [&] (int b) { song.ppq = start + b * 441 / fs * 1.5; });
        int wrong = 0, looked = 0;
        for (size_t n = 480; n + 48 < y.size(); n += 480)
        {
            const double beat = start + (static_cast<double> (n) + 24 - 5) / fs * 1.5, part = beat - std::floor (beat);
            if (std::abs (part - 0.5) < 0.01 || part < 0.01 || part > 0.99) continue;
            double s = 0;
            for (size_t k = 0; k < 48; ++k) s += std::abs (static_cast<double> (y[n + k]));
            wrong += (s / 48 > 0.09) != (part < 0.5);
            ++looked;
        }
        check (wrong == 0 && looked > 300, "chop follows the song position at 90 bpm (points in the wrong state)", wrong);
        p.setPlayHead (nullptr);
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

    check (allocations == 0, "memory allocations inside processBlock, whole run", allocations);

    if (shot.isNotEmpty())
    {
        const char* page = std::getenv ("PLLGLITCH_SHOT_PAGE");
        PllGlitchProcessor p;
        if (const char* k = std::getenv ("PLLGLITCH_SHOT_PRESET")) p.presets.loadFactory (std::atoi (k));
        Song song;
        p.setPlayHead (&song);
        p.editorPage = page != nullptr ? std::atoi (page) : 0;
        playPrepare (p);
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
        if (page != nullptr && *page == '2') { auto& c = *find<CurveEditor> (*e); c.setTool (CurveEditor::Tool::points); const auto n = p.curves.curve (0).nodes()[1]; c.mouseDown (mouse (c, c.toScreen (n.x, n.y), c.toScreen (n.x, n.y))); c.mouseUp (mouse (c, {}, {})); }
        auto x = test::pluck (110, 1.6, fs);
        for (double f : { 146.83, 220.0, 329.63 }) { const auto y = test::pluck (f, 1.2, fs); x.insert (x.end(), y.begin(), y.end()); }
        auto* timer = dynamic_cast<juce::Timer*> (e.get());
        play (p, x, 1600, [timer, &song] (int b) { song.ppq = b * 1600 / 48000.0 * 2; if (timer != nullptr) timer->timerCallback(); });
        const auto image = e->createComponentSnapshot (e->getLocalBounds(), true, 1.5f);
        juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile (shot);
        out.deleteFile();
        juce::FileOutputStream s (out);
        juce::PNGImageFormat().writeImageToStream (image, s);
    }
    return test::finish();
}

JUCE_END_IGNORE_WARNINGS_GCC_LIKE
