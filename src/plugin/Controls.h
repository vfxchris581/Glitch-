#pragma once
#include "Displays.h"

// A knob with its name, value box, tooltip and a right-click menu for MIDI learn and reset.
class Knob : public juce::Component
{
public:
    Knob (PllGlitchProcessor&, const juce::String& parameterId, const juce::String& title, const juce::String& tip, bool large);
    void resized() override;
    void paint (juce::Graphics&) override;
    void enablementChanged() override { slider.setEnabled (isEnabled()); repaint(); }
    void showDetents (const juce::String& spaceSeparatedLabels);
    void refreshMidi();

private:
    struct MenuSlider : juce::Slider
    {
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); return; }
            juce::Slider::mouseDown (e);
        }
        void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) juce::Slider::mouseDrag (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) juce::Slider::mouseUp (e); }
        std::function<void()> onMenu;
    };

    void showMenu();

    PllGlitchProcessor& processor;
    juce::RangedAudioParameter& parameter;
    juce::String title, badge;
    MenuSlider slider;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
    const bool large;
};

// On/off switch, drop-down and tab-style pair bound to a parameter.
class Switch : public juce::ToggleButton
{
public:
    Switch (PllGlitchProcessor& p, const juce::String& id, const juce::String& label, const juce::String& tip)
        : juce::ToggleButton (label), attachment (p.state, id, *this) { setTooltip (tip); setTitle (p.state.getParameter (id)->getName (64)); }

private:
    juce::AudioProcessorValueTreeState::ButtonAttachment attachment;
};

class Choice : public juce::ComboBox
{
public:
    Choice (PllGlitchProcessor& p, const juce::String& id, const juce::String& tip)
    {
        auto* parameter = dynamic_cast<juce::AudioParameterChoice*> (p.state.getParameter (id));
        jassert (parameter != nullptr);
        addItemList (parameter->choices, 1);
        setTooltip (tip);
        setTitle (parameter->getName (64));
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.state, id, *this);
    }

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};
