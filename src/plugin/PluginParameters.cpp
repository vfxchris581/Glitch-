#include "PluginParameters.h"

using namespace juce;

static std::unique_ptr<AudioParameterFloat> percent (const char* id, const String& name, float def, bool bipolar = false)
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
    return layout;
}

ParameterReader::ParameterReader (AudioProcessorValueTreeState& s)
{
    auto get = [&s] (const char* id) { auto* p = s.getRawParameterValue (id); jassert (p != nullptr); return p; };
    glitch = get (ids::glitch);             confusion = get (ids::confusion);   lockUp = get (ids::lockUp);
    frequency = get (ids::frequency);       route = get (ids::route);           carrier = get (ids::carrier);
    carrierSource = get (ids::carrierSource);
    inputGain = get (ids::inputGain);       outputGain = get (ids::outputGain); mix = get (ids::mix);
    sensitivity = get (ids::sensitivity);   tracking = get (ids::tracking);     instability = get (ids::instability);
    noise = get (ids::noise);               autoLevel = get (ids::autoLevel);   width = get (ids::width);
    shape = get (ids::shape);               dynamics = get (ids::dynamics);     originalMode = get (ids::originalMode);
    bypass = get (ids::bypass);
}

pllglitch::Params ParameterReader::read() const noexcept
{
    pllglitch::Params p;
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
    return p;
}
