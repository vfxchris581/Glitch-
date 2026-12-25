#pragma once
#include "Controls.h"
#include "DesignerPage.h"
#include "RhythmPage.h"

class PllGlitchEditor : public juce::AudioProcessorEditor, public juce::Timer
{
public:
    explicit PllGlitchEditor (PllGlitchProcessor&);
    ~PllGlitchEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    static constexpr int baseWidth = 960, baseHeight = 640;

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
    void showPage (int index);
    void paintPedal (juce::Graphics&);

    PllGlitchProcessor& processor;
    PedalLookAndFeel look;
    Content content { *this };

    struct PedalPage : juce::Component
    {
        explicit PedalPage (PllGlitchEditor& e) : editor (e) { setInterceptsMouseClicks (false, true); }
        void paint (juce::Graphics& g) override { editor.paintPedal (g); }
        PllGlitchEditor& editor;
    } pedalPage { *this };
    RhythmPage rhythmPage;
    DesignerPage designerPage;
    juce::TextButton tabs[3];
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
