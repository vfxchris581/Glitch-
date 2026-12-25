#pragma once
#include "../dsp/EffectChain.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace ids
{
inline constexpr auto glitch = "glitch", confusion = "confusion", lockUp = "lockup", frequency = "frequency",
    route = "route", carrier = "carrier", carrierSource = "carrier_source", inputGain = "input_gain",
    outputGain = "output_gain", mix = "mix", sensitivity = "sensitivity", tracking = "tracking",
    instability = "instability", noise = "noise", autoLevel = "auto_level", width = "width", shape = "shape",
    dynamics = "dynamics", originalMode = "original_mode", bypass = "bypass",
    chopOn = "chop_on", chopSync = "chop_sync", chopRate = "chop_rate", chopDivision = "chop_division", chopDepth = "chop_depth",
    chopGate = "chop_gate", chopShape = "chop_shape", chopSwing = "chop_swing", chopSmooth = "chop_smooth", chopPattern = "chop_pattern",
    plateOn = "plate_on", plateDecay = "plate_decay", platePreDelay = "plate_predelay", plateDamping = "plate_damping",
    plateDiffusion = "plate_diffusion", plateModulation = "plate_modulation", plateWidth = "plate_width",
    plateSend = "plate_send", chopSend = "chop_send", plateLevel = "plate_level";

// Per curve: curve(0, on) is "curve_a_on".
inline constexpr auto on = "on", destination = "destination", amount = "amount", sync = "sync", length = "length",
    seconds = "seconds", direction = "direction", loop = "loop";
inline juce::String curve (int index, const char* what) { return juce::String ("curve_") + juce::String::charToString (static_cast<juce::juce_wchar> ('a' + index)) + "_" + what; }
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

// Reads the live values without locking or looking anything up by name.
class ParameterReader
{
public:
    explicit ParameterReader (juce::AudioProcessorValueTreeState&);
    pllglitch::ChainParams read() const noexcept;       // everything but the custom chop pattern
    bool bypassed() const noexcept { return bypass->load() > 0.5f; }

private:
    std::atomic<float> *glitch, *confusion, *lockUp, *frequency, *route, *carrier, *carrierSource, *inputGain, *outputGain,
        *mix, *sensitivity, *tracking, *instability, *noise, *autoLevel, *width, *shape, *dynamics, *originalMode, *bypass,
        *chopOn, *chopSync, *chopRate, *chopDivision, *chopDepth, *chopGate, *chopShape, *chopSwing, *chopSmooth, *chopPattern,
        *plateOn, *plateDecay, *platePreDelay, *plateDamping, *plateDiffusion, *plateModulation, *plateWidth, *plateSend, *chopSend, *plateLevel;

    struct CurveValues { std::atomic<float> *on, *destination, *amount, *sync, *length, *seconds, *direction, *loop; };
    std::array<CurveValues, pllglitch::numCurves> curves;
};
