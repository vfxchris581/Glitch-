#pragma once
#include "../dsp/EffectChain.h"
#include "CurveStore.h"
#include "MidiLearn.h"
#include "PluginParameters.h"
#include "PresetManager.h"
#include "UndoHistory.h"

class PllGlitchProcessor : public juce::AudioProcessor
{
public:
    PllGlitchProcessor();

    void prepareToPlay (double sampleRate, int maximumBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter (ids::bypass); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // What the editor shows. Written by the audio thread, read by the message thread.
    struct Display
    {
        std::atomic<float> inputPeak { 0 }, outputPeak { 0 }, trackedHz { 0 }, outputHz { 0 }, error { 0 };
        std::atomic<bool> gateOpen { false }, held { false };
        std::array<std::atomic<float>, pllglitch::numCurves> curvePosition {};
        std::atomic<int> chopStep { -1 };
    } display;

private:
    pllglitch::EffectChain chain;       // first, so that everything below can refer to it

public:
    juce::AudioProcessorValueTreeState state;
    CurveStore curves;
    PresetManager presets;
    MidiLearn midi;
    UndoHistory history;
    std::atomic<int> editorWidth { 0 }, editorPage { 0 };

private:
    static constexpr int delaySize = 8;     // power of two above the engine's latency

    ParameterReader reader;
    float delay[2][delaySize] {};
    int delayAt = 0;
    float active = 1.0f, activeStep = 0.01f;    // 1 = effect, 0 = bypassed

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PllGlitchProcessor)
};
