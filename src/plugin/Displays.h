#pragma once
#include "LookAndFeel.h"
#include "PluginProcessor.h"

// Peak meter, -60 to 0 dBFS, with a clip light that stays until clicked.
class LevelMeter : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit LevelMeter (const juce::String& n) : name (n) {}
    void push (float peak);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { clipped = false; repaint(); }

private:
    juce::String name;
    float db = -100.0f;
    bool clipped = false;
};

// What the loop believes it is hearing, over the last few seconds. Colour is the loop state.
class LoopTrace : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class State { idle, locked, slipping, held };
    void push (float hz, State);
    void paint (juce::Graphics&) override;
    static juce::Colour colourFor (State);

private:
    struct Point { float hz = 0; State state = State::idle; };
    std::array<Point, 180> points;
    size_t head = 0;
};
