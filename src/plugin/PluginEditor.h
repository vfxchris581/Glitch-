#pragma once
#include "Displays.h"

// A knob with its name, value box, tooltip and a right-click menu for MIDI learn and reset.
class Knob : public juce::Component
{
public:
    Knob (PllGlitchProcessor&, const char* parameterId, const juce::String& title, const juce::String& tip, bool large);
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

class PllGlitchEditor : public juce::AudioProcessorEditor, public juce::Timer
{
public:
    explicit PllGlitchEditor (PllGlitchProcessor&);
    ~PllGlitchEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    static constexpr int baseWidth = 960, baseHeight = 600;

    // Everything is laid out once at base size and scaled as a whole.
    struct Content : juce::Component
    {
        explicit Content (PllGlitchEditor& e) : editor (e) {}
        void paint (juce::Graphics& g) override { editor.paintContent (g); }
        PllGlitchEditor& editor;
    };

    void paintContent (juce::Graphics&);
    void layoutContent();
    void timerCallback() override;
    void refreshPresetMenu();
    void presetChosen();
    void savePreset();
    void updateAdvanced();

    PllGlitchProcessor& processor;
    PedalLookAndFeel look;
    Content content { *this };
    juce::TooltipWindow tooltips { this, 600 };

    juce::TextButton previous { "<" }, next { ">" }, save { "Save" }, remove { "Delete" }, undo { "Undo" }, redo { "Redo" };
    juce::ComboBox presetBox;
    juce::String shownPreset;
    std::unique_ptr<juce::AlertWindow> dialog;

    LevelMeter inputMeter { "IN" }, outputMeter { "OUT" };
    LoopTrace trace;
    juce::Label status;
    LoopTrace::State loopState = LoopTrace::State::idle;

    Knob glitch, confusion, lockUp, frequency, carrier;
    juce::TextButton routeMix { "Mix" }, routeVca { "VCA" }, carrierInternal { "Internal" }, carrierSidechain { "Sidechain" };
    juce::ParameterAttachment routeAttachment, carrierSourceAttachment, frequencyWatch;

    juce::ToggleButton original { "Original Mode" }, autoLevel { "Auto Level" }, bypass { "Bypass" };
    juce::AudioProcessorValueTreeState::ButtonAttachment originalAttachment, autoLevelAttachment, bypassAttachment;
    Knob inputGain, outputGain, mix, sensitivity, tracking, instability, noise, dynamics, shape, width;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PllGlitchEditor)
};
