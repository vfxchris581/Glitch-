#include "MidiLearn.h"

using namespace juce;

MidiLearn::MidiLearn (AudioProcessor& p) : processor (p)
{
    for (auto& m : map) m = -1;
    for (auto& v : pending) v = -1;
    startTimerHz (60);
}

void MidiLearn::process (const MidiBuffer& midi, bool offline) noexcept
{
    for (const auto meta : midi)
    {
        // Three raw bytes: nothing here allocates.
        if (meta.numBytes != 3 || (meta.data[0] & 0xf0) != 0xb0) continue;
        const int cc = meta.data[1] & 127, value = meta.data[2] & 127;
        if (cc >= 120) continue;                                // channel mode messages

        const int target = learning.exchange (-1);
        if (target >= 0) assign (cc, target);
        if (map[static_cast<size_t> (cc)].load() < 0) continue;
        if (offline) set (cc, value);
        else pending[static_cast<size_t> (cc)] = value;
    }
}

void MidiLearn::set (int cc, int value) noexcept
{
    const auto& params = processor.getParameters();
    const int index = map[static_cast<size_t> (cc)].load();
    if (isPositiveAndBelow (index, params.size()))
        params.getUnchecked (index)->setValueNotifyingHost (static_cast<float> (value) / 127.0f);
}

void MidiLearn::applyPending()
{
    for (int cc = 0; cc < 128; ++cc)
    {
        const int v = pending[static_cast<size_t> (cc)].exchange (-1);
        if (v >= 0) set (cc, v);
    }
}

void MidiLearn::assign (int cc, int index) noexcept
{
    clear (index);
    map[static_cast<size_t> (cc)] = index;
}

void MidiLearn::clear (int index) noexcept
{
    for (auto& m : map) { int expected = index; m.compare_exchange_strong (expected, -1); }
}

int MidiLearn::ccFor (int index) const
{
    for (size_t cc = 0; cc < map.size(); ++cc) if (map[cc].load() == index) return static_cast<int> (cc);
    return -1;
}

XmlElement* MidiLearn::createXml() const
{
    auto* xml = new XmlElement ("MIDI");
    const auto& params = processor.getParameters();
    for (size_t cc = 0; cc < map.size(); ++cc)
        if (auto* p = dynamic_cast<AudioProcessorParameterWithID*> (params[map[cc].load()]))
        {
            auto* e = xml->createNewChildElement ("CC");
            e->setAttribute ("number", static_cast<int> (cc));
            e->setAttribute ("parameter", p->paramID);
        }
    return xml;
}

void MidiLearn::restore (const XmlElement* xml)
{
    for (auto& m : map) m = -1;
    for (auto& v : pending) v = -1;
    learning = -1;
    if (xml == nullptr) return;
    for (auto* e : xml->getChildWithTagNameIterator ("CC"))
        for (auto* param : processor.getParameters())
            if (auto* p = dynamic_cast<AudioProcessorParameterWithID*> (param))
                if (p->paramID == e->getStringAttribute ("parameter") && isPositiveAndBelow (e->getIntAttribute ("number", -1), 120))
                    map[static_cast<size_t> (e->getIntAttribute ("number"))] = p->getParameterIndex();
}
