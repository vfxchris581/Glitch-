// Undo for things a person did in the editor: knob gestures and preset changes. Host automation and MIDI do not
// send gestures, so they never fill the history.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

class UndoHistory : private juce::AudioProcessorListener
{
public:
    explicit UndoHistory (juce::AudioProcessor& p) : processor (p) { processor.addListener (this); }
    ~UndoHistory() override { processor.removeListener (this); }

    // Call before changing several parameters at once.
    void remember() { push (capture()); }
    void undo() { step (past, future); }
    void redo() { step (future, past); }
    bool canUndo() const { return ! past.empty(); }
    bool canRedo() const { return ! future.empty(); }
    void clear() { past.clear(); future.clear(); }

private:
    using Snapshot = std::vector<float>;

    Snapshot capture() const
    {
        Snapshot s;
        for (auto* p : processor.getParameters()) s.push_back (p->getValue());
        return s;
    }

    void push (Snapshot s)
    {
        past.push_back (std::move (s));
        if (past.size() > 100) past.erase (past.begin());
        future.clear();
    }

    void step (std::vector<Snapshot>& from, std::vector<Snapshot>& to)
    {
        if (from.empty()) return;
        to.push_back (capture());
        const auto s = from.back();
        from.pop_back();
        const auto& params = processor.getParameters();
        for (size_t i = 0; i < s.size(); ++i)
        {
            auto* p = params[static_cast<int> (i)];
            if (! juce::exactlyEqual (p->getValue(), s[i])) p->setValueNotifyingHost (s[i]);
        }
    }

    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int) override { if (gestures++ == 0) before = capture(); }
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int) override
    {
        if (gestures > 0 && --gestures == 0 && capture() != before) push (before);
    }

    juce::AudioProcessor& processor;
    std::vector<Snapshot> past, future;
    Snapshot before;
    int gestures = 0;
};
