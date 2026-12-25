// Undo for things a person did in the editor: knob gestures, drawing and preset changes. Host automation and MIDI do not
// send gestures, so they never fill the history.
#pragma once
#include "CurveStore.h"
#include <juce_audio_processors/juce_audio_processors.h>

class UndoHistory : private juce::AudioProcessorListener
{
public:
    UndoHistory (juce::AudioProcessor& p, CurveStore& c) : processor (p), curves (c) { processor.addListener (this); }
    ~UndoHistory() override { processor.removeListener (this); }

    // Call before changing several parameters at once, or a drawing.
    void remember() { push (capture()); }
    void forgetLast() { if (! past.empty()) past.pop_back(); }      // the change turned out to be none
    void undo() { step (past, future); }
    void redo() { step (future, past); }
    bool canUndo() const { return ! past.empty(); }
    bool canRedo() const { return ! future.empty(); }
    void clear() { past.clear(); future.clear(); }

private:
    struct Snapshot
    {
        std::vector<float> values;
        CurveStore::Contents drawings;
        bool operator== (const Snapshot& o) const { return values == o.values && drawings == o.drawings; }
    };

    Snapshot capture() const
    {
        Snapshot s;
        for (auto* p : processor.getParameters()) s.values.push_back (p->getValue());
        s.drawings = curves.contents();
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
        for (size_t i = 0; i < s.values.size(); ++i)
        {
            auto* p = params[static_cast<int> (i)];
            if (! juce::exactlyEqual (p->getValue(), s.values[i])) p->setValueNotifyingHost (s.values[i]);
        }
        if (! (curves.contents() == s.drawings)) curves.setContents (s.drawings);
    }

    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int) override { if (gestures++ == 0) before = capture(); }
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int) override
    {
        if (gestures > 0 && --gestures == 0 && ! (capture() == before)) push (before);
    }

    juce::AudioProcessor& processor;
    CurveStore& curves;
    std::vector<Snapshot> past, future;
    Snapshot before;
    int gestures = 0;
};
