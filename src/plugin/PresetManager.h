#pragma once
#include "CurveStore.h"
#include <juce_audio_processors/juce_audio_processors.h>

// Factory presets are compiled in; user presets are small XML files that include the drawn curves and chop pattern. A preset never touches Input Gain or Bypass:
// those belong to the player's guitar and session, not to the sound.
class PresetManager
{
public:
    PresetManager (juce::AudioProcessorValueTreeState&, CurveStore&, juce::File userFolder = defaultFolder());

    static juce::File defaultFolder();
    static constexpr auto fileExtension = ".pllglitch";

    juce::StringArray factoryNames() const;
    juce::StringArray userNames() const;

    bool loadFactory (int index);
    bool loadUser (const juce::String& name);
    bool saveUser (const juce::String& name);       // overwrites
    bool deleteUser (const juce::String& name);
    void step (int delta);                          // previous / next through factory, then user

    juce::String currentName() const { return current; }
    void setCurrentName (const juce::String& n) { current = n; }
    juce::File folder() const { return userFolder; }

private:
    void apply (const std::function<float (juce::RangedAudioParameter&)>& valueFor);
    juce::File fileFor (const juce::String& name) const;

    juce::AudioProcessorValueTreeState& state;
    CurveStore& curves;
    juce::File userFolder;
    juce::String current;
};
