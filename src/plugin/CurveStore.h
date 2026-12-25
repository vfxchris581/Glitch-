#pragma once
#include "../dsp/EffectChain.h"
#include <juce_audio_processors/juce_audio_processors.h>

// The parts of a sound that are not parameters: four drawn curves and the custom chop pattern. Safe to use from any
// thread except the audio thread, which gets curves through EffectChain's lock-free exchange and the pattern through
// atomics.
class CurveStore
{
public:
    struct Contents
    {
        std::array<pllglitch::Curve, pllglitch::numCurves> curves;
        pllglitch::ChopPattern pattern = defaultPattern();
        bool operator== (const Contents& o) const { return curves == o.curves && pattern == o.pattern; }
    };

    explicit CurveStore (pllglitch::EffectChain&);

    pllglitch::Curve curve (int index) const;
    void setCurve (int index, const pllglitch::Curve&);
    void setStep (int step, float level);
    float step (int index) const { return pattern[static_cast<size_t> (index)].load (std::memory_order_relaxed); }
    pllglitch::ChopPattern customPattern() const noexcept;      // audio thread welcome

    Contents contents() const;
    void setContents (const Contents&);
    int version() const { return changes.load(); }              // for editors that poll

    void addToXml (juce::XmlElement& parent) const;
    void restoreFromXml (const juce::XmlElement& parent);       // anything missing goes to its default

    static juce::String toText (const pllglitch::Curve&);
    static std::optional<pllglitch::Curve> fromText (const juce::String&);
    static pllglitch::ChopPattern defaultPattern() { return pllglitch::chopPatterns[3].steps; }

private:
    pllglitch::EffectChain& chain;
    juce::CriticalSection lock;
    std::array<pllglitch::Curve, pllglitch::numCurves> curves;
    std::array<std::atomic<float>, pllglitch::chopSteps> pattern;
    std::atomic<int> changes { 0 };
};

// Shapes on disk, one small XML file each, shared by all four curves and every session.
class ShapeLibrary
{
public:
    explicit ShapeLibrary (juce::File f = defaultFolder()) : folder (std::move (f)) {}

    static juce::File defaultFolder();
    static constexpr auto fileExtension = ".pllcurve";

    juce::StringArray names() const;
    bool save (const juce::String& name, const pllglitch::Curve&) const;
    std::optional<pllglitch::Curve> load (const juce::String& name) const;
    bool remove (const juce::String& name) const;
    juce::File getFolder() const { return folder; }

    static bool exportTo (const juce::File&, const pllglitch::Curve&);
    static std::optional<pllglitch::Curve> importFrom (const juce::File&);

private:
    juce::File fileFor (const juce::String& name) const;
    juce::File folder;
};
