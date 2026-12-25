// CC to parameter map. The audio thread only touches atomics; values reach the parameters from the message thread
// at 60 Hz during playback, or straight away when the host renders offline.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

class MidiLearn : private juce::Timer
{
public:
    explicit MidiLearn (juce::AudioProcessor&);
    ~MidiLearn() override { stopTimer(); }

    void process (const juce::MidiBuffer&, bool offline) noexcept;     // audio thread

    void learn (int parameterIndex) { learning = parameterIndex; }     // -1 cancels
    int  learningParameter() const { return learning.load(); }
    int  ccFor (int parameterIndex) const;                             // -1 if none
    void assign (int cc, int parameterIndex) noexcept;
    void clear (int parameterIndex) noexcept;

    juce::XmlElement* createXml() const;                               // keyed by parameter ID, so safe across versions
    void restore (const juce::XmlElement*);

    void applyPending();

private:
    void timerCallback() override { applyPending(); }
    void set (int cc, int value) noexcept;

    juce::AudioProcessor& processor;
    std::array<std::atomic<int>, 128> map, pending;
    std::atomic<int> learning { -1 };
};
