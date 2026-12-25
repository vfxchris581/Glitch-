#pragma once
#include "../dsp/Parameters.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace ids
{
inline constexpr auto glitch = "glitch", confusion = "confusion", lockUp = "lockup", frequency = "frequency",
    route = "route", carrier = "carrier", carrierSource = "carrier_source", inputGain = "input_gain",
    outputGain = "output_gain", mix = "mix", sensitivity = "sensitivity", tracking = "tracking",
    instability = "instability", noise = "noise", autoLevel = "auto_level", width = "width", shape = "shape",
    dynamics = "dynamics", originalMode = "original_mode", bypass = "bypass";
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

// Reads the live values without locking or looking anything up by name.
class ParameterReader
{
public:
    explicit ParameterReader (juce::AudioProcessorValueTreeState&);
    pllglitch::Params read() const noexcept;
    bool bypassed() const noexcept { return bypass->load() > 0.5f; }

private:
    std::atomic<float> *glitch, *confusion, *lockUp, *frequency, *route, *carrier, *carrierSource, *inputGain, *outputGain,
        *mix, *sensitivity, *tracking, *instability, *noise, *autoLevel, *width, *shape, *dynamics, *originalMode, *bypass;
};
