#pragma once
#include "Controls.h"

// The 16 steps of the current pattern. Drag to set levels; touching a built-in pattern copies it to Custom first.
class StepGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StepGrid (PllGlitchProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void refresh();

private:
    pllglitch::ChopPattern shown() const;
    int stepAt (float x) const { return juce::jlimit (0, pllglitch::chopSteps - 1, static_cast<int> (x * pllglitch::chopSteps / static_cast<float> (getWidth()))); }
    void set (juce::Point<float>);

    PllGlitchProcessor& processor;
    bool erasing = false;
    juce::Point<float> last;
    int playing = -1, version = -1, pattern = -1;
};

class RhythmPage : public juce::Component
{
public:
    explicit RhythmPage (PllGlitchProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();         // 30 Hz

private:
    PllGlitchProcessor& processor;
    Switch chopOn, chopSync, plateOn;
    Choice pattern;
    StepGrid grid;
    Knob rate, division, depth, gate, shape, swing, smooth;
    Knob decay, preDelay, damping, diffusion, modulation, width, plateSend, chopSend, level;
};
