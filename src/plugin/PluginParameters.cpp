#include "PluginParameters.h"

using namespace juce;

static std::unique_ptr<AudioParameterFloat> percent (const String& id, const String& name, float def, bool bipolar = false)
{
    return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
        NormalisableRange<float> (bipolar ? -1.0f : 0.0f, 1.0f), def,
        AudioParameterFloatAttributes()
            .withLabel ("%")
            .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)); })
            .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue() / 100.0f; }));
}

static std::unique_ptr<AudioParameterFloat> gain (const char* id, const String& name)
{
    return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (-24.0f, 24.0f), 0.0f,
        AudioParameterFloatAttributes()
            .withLabel ("dB")
            .withStringFromValueFunction ([] (float v, int) { return String (std::abs (v) < 0.05f ? 0.0f : v, 1); })
            .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue(); }));
}

static std::unique_ptr<AudioParameterFloat> quantity (const String& id, const String& name, float lo, float hi, float centre, float def, const String& unit, int places)
{
    NormalisableRange<float> range (lo, hi);
    range.setSkewForCentre (centre);
    return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, range, def,
        AudioParameterFloatAttributes()
            .withLabel (unit)
            .withStringFromValueFunction ([places] (float v, int) { return String (v, v >= 100.0f ? 0 : places); })
            .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue(); }));
}

static std::unique_ptr<AudioParameterChoice> choice (const String& id, const String& name, const StringArray& items, int def)
{
    return std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def);
}

static std::unique_ptr<AudioParameterBool> toggle (const String& id, const String& name, bool def)
{
    return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def);
}

AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    const pllglitch::Params d;
    auto f = [] (double v) { return static_cast<float> (v); };

    NormalisableRange<float> carrierRange (10.0f, 2000.0f);
    carrierRange.setSkewForCentre (120.0f);

    auto pedal = std::make_unique<AudioProcessorParameterGroup> ("pedal", "Pedal", "|",
        percent (ids::glitch, "Glitch", f (d.glitch)),
        percent (ids::confusion, "Confusion", f (d.confusion)),
        percent (ids::lockUp, "Lock-Up", f (d.lockUp)),
        std::make_unique<AudioParameterChoice> (ParameterID { ids::frequency, 1 }, "Frequency",
            StringArray { "+1 oct", "+2 oct", "+3 oct", "+4 oct", "+5 oct", "+6 oct", "A", "B", "C", "D" }, 0),
        std::make_unique<AudioParameterChoice> (ParameterID { ids::route, 1 }, "Route", StringArray { "Mix", "VCA" }, 0),
        std::make_unique<AudioParameterFloat> (ParameterID { ids::carrier, 1 }, "Carrier", carrierRange, f (d.carrierHz),
            AudioParameterFloatAttributes()
                .withLabel ("Hz")
                .withStringFromValueFunction ([] (float v, int) { return String (v, v < 100.0f ? 1 : 0); })
                .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue(); })),
        std::make_unique<AudioParameterChoice> (ParameterID { ids::carrierSource, 1 }, "Carrier Source", StringArray { "Internal", "Sidechain" }, 0));

    auto levels = std::make_unique<AudioProcessorParameterGroup> ("levels", "Levels", "|",
        gain (ids::inputGain, "Input Gain"),
        gain (ids::outputGain, "Output Gain"));

    auto advanced = std::make_unique<AudioProcessorParameterGroup> ("advanced", "Advanced", "|",
        std::make_unique<AudioParameterBool> (ParameterID { ids::originalMode, 1 }, "Original Mode", d.originalMode),
        percent (ids::mix, "Mix", f (d.mix)),
        percent (ids::sensitivity, "Sensitivity", f (d.sensitivity)),
        percent (ids::tracking, "Tracking", f (d.tracking)),
        percent (ids::instability, "Instability", f (d.instability)),
        percent (ids::noise, "Noise", f (d.noise)),
        percent (ids::dynamics, "Dynamics", f (d.dynamics)),
        percent (ids::shape, "Shape", f (d.shape), true),
        percent (ids::width, "Width", f (d.width)),
        std::make_unique<AudioParameterBool> (ParameterID { ids::autoLevel, 1 }, "Auto Level", d.autoLevel));

    AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::move (pedal), std::move (levels), std::move (advanced),
                std::make_unique<AudioParameterBool> (ParameterID { ids::bypass, 1 }, "Bypass", false));

    // Added in 0.10, after everything that existed so older sessions and automation keep their places.
    const pllglitch::ChainParams c;
    StringArray divisions, patterns, lengths;
    for (auto& v : pllglitch::chopDivisions) divisions.add (v.name);
    for (auto& v : pllglitch::chopPatterns) patterns.add (v.name);
    patterns.add ("Custom");
    for (auto& v : pllglitch::curveLengths) lengths.add (v.name);

    layout.add (std::make_unique<AudioProcessorParameterGroup> ("chop", "Chop", "|",
        toggle  (ids::chopOn, "Chop", c.chop.on),
        toggle  (ids::chopSync, "Chop Sync", c.chop.sync),
        quantity (ids::chopRate, "Chop Rate", 0.25f, 40.0f, 6.0f, f (c.chop.rateHz), "Hz", 2),
        choice  (ids::chopDivision, "Chop Step", divisions, c.chop.division),
        percent (ids::chopDepth, "Chop Depth", f (c.chop.depth)),
        percent (ids::chopGate, "Chop Gate", f (c.chop.gate)),
        percent (ids::chopShape, "Chop Shape", f (c.chop.shape), true),
        percent (ids::chopSwing, "Chop Swing", f (c.chop.swing)),
        percent (ids::chopSmooth, "Chop Smooth", f (c.chop.smooth)),
        choice  (ids::chopPattern, "Chop Pattern", patterns, c.chop.pattern)));

    layout.add (std::make_unique<AudioProcessorParameterGroup> ("plate", "Plate", "|",
        toggle  (ids::plateOn, "Plate", c.plateOn),
        quantity (ids::plateDecay, "Plate Decay", 0.3f, 20.0f, 2.5f, f (c.plate.decaySeconds), "s", 1),
        quantity (ids::platePreDelay, "Plate Pre-Delay", 0.0f, f (pllglitch::PlateReverb::maxPreDelayMs), 40.0f, f (c.plate.preDelayMs), "ms", 0),
        percent (ids::plateDamping, "Plate Damping", f (c.plate.damping)),
        percent (ids::plateDiffusion, "Plate Diffusion", f (c.plate.diffusion)),
        percent (ids::plateModulation, "Plate Modulation", f (c.plate.modulation)),
        std::make_unique<AudioParameterFloat> (ParameterID { ids::plateWidth, 1 }, "Plate Width", NormalisableRange<float> (0.0f, 1.5f), f (c.plate.width),
            AudioParameterFloatAttributes()
                .withLabel ("%")
                .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)); })
                .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue() / 100.0f; })),
        percent (ids::plateSend, "Plate Send", f (c.plateSend)),
        percent (ids::chopSend, "Chop Reverb Send", f (c.chopSend)),
        percent (ids::plateLevel, "Plate Level", f (c.plateLevel))));

    const StringArray destinations { "PLL Reference", "Multiplier", "Pitch", "Glitch", "Confusion", "Lock-Up", "Chop Rate", "Chop Depth" };
    const pllglitch::Destination first[] { pllglitch::Destination::pitch, pllglitch::Destination::multiplier, pllglitch::Destination::glitch, pllglitch::Destination::chopRate };
    for (int i = 0; i < pllglitch::numCurves; ++i)
    {
        const pllglitch::CurveParams k;
        const String name = "Curve " + String::charToString (static_cast<juce_wchar> ('A' + i));
        layout.add (std::make_unique<AudioProcessorParameterGroup> (ids::curve (i, "group"), name, "|",
            toggle  (ids::curve (i, ids::on), name, k.on),
            choice  (ids::curve (i, ids::destination), name + " Destination", destinations, static_cast<int> (first[i])),
            percent (ids::curve (i, ids::amount), name + " Amount", f (k.amount)),
            toggle  (ids::curve (i, ids::sync), name + " Sync", k.sync),
            choice  (ids::curve (i, ids::length), name + " Length", lengths, k.length),
            quantity (ids::curve (i, ids::seconds), name + " Time", 0.05f, 60.0f, 3.0f, f (k.seconds), "s", 2),
            choice  (ids::curve (i, ids::direction), name + " Direction", StringArray { "Forward", "Reverse", "Ping-Pong" }, static_cast<int> (k.direction)),
            toggle  (ids::curve (i, ids::loop), name + " Loop", k.loop)));
    }
    return layout;
}

ParameterReader::ParameterReader (AudioProcessorValueTreeState& s)
{
    auto get = [&s] (const String& id) { auto* p = s.getRawParameterValue (id); jassert (p != nullptr); return p; };
    glitch = get (ids::glitch);             confusion = get (ids::confusion);   lockUp = get (ids::lockUp);
    frequency = get (ids::frequency);       route = get (ids::route);           carrier = get (ids::carrier);
    carrierSource = get (ids::carrierSource);
    inputGain = get (ids::inputGain);       outputGain = get (ids::outputGain); mix = get (ids::mix);
    sensitivity = get (ids::sensitivity);   tracking = get (ids::tracking);     instability = get (ids::instability);
    noise = get (ids::noise);               autoLevel = get (ids::autoLevel);   width = get (ids::width);
    shape = get (ids::shape);               dynamics = get (ids::dynamics);     originalMode = get (ids::originalMode);
    bypass = get (ids::bypass);

    chopOn = get (ids::chopOn);             chopSync = get (ids::chopSync);     chopRate = get (ids::chopRate);
    chopDivision = get (ids::chopDivision); chopDepth = get (ids::chopDepth);   chopGate = get (ids::chopGate);
    chopShape = get (ids::chopShape);       chopSwing = get (ids::chopSwing);   chopSmooth = get (ids::chopSmooth);
    chopPattern = get (ids::chopPattern);
    plateOn = get (ids::plateOn);           plateDecay = get (ids::plateDecay); platePreDelay = get (ids::platePreDelay);
    plateDamping = get (ids::plateDamping); plateDiffusion = get (ids::plateDiffusion);
    plateModulation = get (ids::plateModulation);                               plateWidth = get (ids::plateWidth);
    plateSend = get (ids::plateSend);       chopSend = get (ids::chopSend);     plateLevel = get (ids::plateLevel);
    for (int i = 0; i < pllglitch::numCurves; ++i)
    {
        auto c = [&] (const char* what) { return get (ids::curve (i, what)); };
        curves[static_cast<size_t> (i)] = { c (ids::on), c (ids::destination), c (ids::amount), c (ids::sync), c (ids::length), c (ids::seconds), c (ids::direction), c (ids::loop) };
    }
}

pllglitch::ChainParams ParameterReader::read() const noexcept
{
    pllglitch::ChainParams all;
    auto& p = all.pedal;
    p.glitch = glitch->load();
    p.confusion = confusion->load();
    p.lockUp = lockUp->load();
    p.frequency = static_cast<pllglitch::Frequency> (jlimit (0, pllglitch::numFrequencyPositions - 1, roundToInt (frequency->load())));
    p.routing = route->load() > 0.5f ? pllglitch::Routing::vca : pllglitch::Routing::mix;
    p.carrierHz = carrier->load();
    p.carrierSource = carrierSource->load() > 0.5f ? pllglitch::CarrierSource::sidechain : pllglitch::CarrierSource::internal;
    p.inputGainDb = inputGain->load();
    p.outputGainDb = outputGain->load();
    p.mix = mix->load();
    p.sensitivity = sensitivity->load();
    p.tracking = tracking->load();
    p.instability = instability->load();
    p.noise = noise->load();
    p.autoLevel = autoLevel->load() > 0.5f;
    p.width = width->load();
    p.shape = shape->load();
    p.dynamics = dynamics->load();
    p.originalMode = originalMode->load() > 0.5f;

    auto isOn = [] (const std::atomic<float>* v) { return v->load() > 0.5f; };
    auto index = [] (const std::atomic<float>* v, int count) { return jlimit (0, count - 1, roundToInt (v->load())); };
    auto& c = all.chop;
    c.on = isOn (chopOn);
    c.sync = isOn (chopSync);
    c.rateHz = chopRate->load();
    c.division = index (chopDivision, pllglitch::numChopDivisions);
    c.depth = chopDepth->load();
    c.gate = chopGate->load();
    c.shape = chopShape->load();
    c.swing = chopSwing->load();
    c.smooth = chopSmooth->load();
    c.pattern = index (chopPattern, pllglitch::numChopPatterns + 1);

    all.plateOn = isOn (plateOn);
    all.plate = { plateDecay->load(), platePreDelay->load(), plateDamping->load(), plateDiffusion->load(), plateModulation->load(), plateWidth->load() };
    all.plateSend = plateSend->load();
    all.chopSend = chopSend->load();
    all.plateLevel = plateLevel->load();

    for (size_t i = 0; i < curves.size(); ++i)
    {
        const auto& v = curves[i];
        auto& k = all.curves[i];
        k.on = isOn (v.on);
        k.destination = static_cast<pllglitch::Destination> (index (v.destination, pllglitch::numDestinations));
        k.amount = v.amount->load();
        k.sync = isOn (v.sync);
        k.length = index (v.length, pllglitch::numCurveLengths);
        k.seconds = v.seconds->load();
        k.direction = static_cast<pllglitch::Direction> (index (v.direction, 3));
        k.loop = isOn (v.loop);
    }
    return all;
}
