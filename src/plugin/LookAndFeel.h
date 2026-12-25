#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace colours
{
const juce::Colour chassis { 0xff131517 }, panel { 0xff1c1f22 }, line { 0xff33383d }, well { 0xff0c0d0f },
    text { 0xffe6e4de }, dim { 0xff9a9c9b }, knob { 0xff2b2f33 }, knobEdge { 0xff454b51 },
    locked { 0xff63d2b4 }, slipping { 0xfff2a541 }, held { 0xffef5b5b };

// One per drawn curve, kept apart from the three loop-state colours.
inline juce::Colour curve (int index)
{
    const juce::Colour c[] { juce::Colour (0xff6fb3ff), juce::Colour (0xffe58ac6), juce::Colour (0xffe9d36b), juce::Colour (0xffa993f5) };
    return c[index & 3];
}
}

class PedalLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PedalLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::Font (juce::FontOptions (13.0f)); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::Font (juce::FontOptions (14.0f)); }
};
