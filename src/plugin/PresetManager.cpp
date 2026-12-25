#include "PresetManager.h"
#include "PluginParameters.h"

using namespace juce;

namespace
{
struct Value { const char* id; float value; };
struct Factory { const char* name; std::vector<Value> values; };    // anything not listed is at its default

const std::vector<Factory>& factory()
{
    static const std::vector<Factory> presets
    {
        { "Stable Octave Up",   {} },
        { "Subtle Glitch",      { { ids::glitch, 0.28f }, { ids::confusion, 0.15f }, { ids::lockUp, 0.10f } } },
        { "Unstable Tracking",  { { ids::glitch, 0.20f }, { ids::confusion, 0.62f }, { ids::lockUp, 0.15f }, { ids::frequency, 1 } } },
        { "Extreme Glitch",     { { ids::glitch, 0.90f }, { ids::confusion, 0.70f }, { ids::lockUp, 0.35f }, { ids::frequency, 2 } } },
        { "Six-Octave Chaos",   { { ids::glitch, 0.65f }, { ids::confusion, 0.80f }, { ids::lockUp, 0.30f }, { ids::frequency, 5 },
                                  { ids::originalMode, 0 }, { ids::mix, 0.55f }, { ids::shape, -0.25f }, { ids::instability, 0.6f } } },
        { "Sustained Lock-Up",  { { ids::glitch, 0.35f }, { ids::confusion, 0.30f }, { ids::lockUp, 0.90f }, { ids::frequency, 1 } } },
        { "Experimental Lead",  { { ids::glitch, 0.35f }, { ids::confusion, 0.20f }, { ids::lockUp, 0.25f }, { ids::frequency, 1 },
                                  { ids::originalMode, 0 }, { ids::mix, 0.62f }, { ids::tracking, 0.65f }, { ids::dynamics, 0.6f }, { ids::shape, 0.15f } } },
        { "Industrial Noise",   { { ids::glitch, 0.80f }, { ids::confusion, 1.00f }, { ids::lockUp, 0.50f }, { ids::frequency, 9 }, { ids::carrier, 57.0f },
                                  { ids::originalMode, 0 }, { ids::mix, 0.70f }, { ids::noise, 0.8f }, { ids::instability, 0.9f }, { ids::width, 0.6f } } },
        { "Experimental Metal", { { ids::glitch, 0.45f }, { ids::confusion, 0.45f }, { ids::lockUp, 0.20f }, { ids::route, 1 },
                                  { ids::originalMode, 0 }, { ids::mix, 0.60f }, { ids::tracking, 0.65f }, { ids::sensitivity, 0.6f } } },
        { "Ambient Glitch",     { { ids::glitch, 0.30f }, { ids::confusion, 0.35f }, { ids::lockUp, 0.75f }, { ids::frequency, 2 },
                                  { ids::originalMode, 0 }, { ids::mix, 0.42f }, { ids::shape, -0.55f }, { ids::width, 1.0f }, { ids::dynamics, 0.7f } } },
    };
    return presets;
}

bool isPersonal (const String& id) { return id == ids::inputGain || id == ids::bypass; }
}

PresetManager::PresetManager (AudioProcessorValueTreeState& s, File f) : state (s), userFolder (std::move (f)), current (factory()[0].name) {}

File PresetManager::defaultFolder()
{
    auto base = File::getSpecialLocation (File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("PLL Glitch").getChildFile ("Presets");
}

StringArray PresetManager::factoryNames() const
{
    StringArray n;
    for (auto& p : factory()) n.add (p.name);
    return n;
}

StringArray PresetManager::userNames() const
{
    StringArray n;
    for (auto& f : userFolder.findChildFiles (File::findFiles, false, String ("*") + fileExtension)) n.add (f.getFileNameWithoutExtension());
    n.sortNatural();
    return n;
}

void PresetManager::apply (const std::function<float (RangedAudioParameter&)>& valueFor)
{
    for (auto* param : state.processor.getParameters())
        if (auto* p = dynamic_cast<RangedAudioParameter*> (param))
            if (! isPersonal (p->paramID))
            {
                const float v = jlimit (0.0f, 1.0f, valueFor (*p));
                if (! exactlyEqual (p->getValue(), v)) p->setValueNotifyingHost (v);
            }
}

bool PresetManager::loadFactory (int index)
{
    if (! isPositiveAndBelow (index, static_cast<int> (factory().size()))) return false;
    const auto& preset = factory()[static_cast<size_t> (index)];
    apply ([&preset] (RangedAudioParameter& p)
    {
        for (auto& v : preset.values) if (p.paramID == v.id) return p.convertTo0to1 (v.value);
        return p.getDefaultValue();
    });
    current = preset.name;
    return true;
}

File PresetManager::fileFor (const String& name) const
{
    const auto legal = File::createLegalFileName (name.trim());
    return legal.isEmpty() ? File() : userFolder.getChildFile (legal + fileExtension);
}

bool PresetManager::loadUser (const String& name)
{
    const auto file = fileFor (name);
    const auto xml = file == File() ? nullptr : parseXML (file);
    if (xml == nullptr || ! xml->hasTagName ("PLLGLITCH_PRESET")) return false;

    std::map<String, float> values;
    for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
        values[e->getStringAttribute ("id")] = static_cast<float> (e->getDoubleAttribute ("value"));

    apply ([&values] (RangedAudioParameter& p)
    {
        const auto it = values.find (p.paramID);
        return it != values.end() && std::isfinite (it->second) ? p.convertTo0to1 (it->second) : p.getDefaultValue();
    });
    current = file.getFileNameWithoutExtension();
    return true;
}

bool PresetManager::saveUser (const String& name)
{
    const auto file = fileFor (name);
    if (file == File() || userFolder.createDirectory().failed()) return false;

    XmlElement xml ("PLLGLITCH_PRESET");
    xml.setAttribute ("version", 1);
    for (auto* param : state.processor.getParameters())
        if (auto* p = dynamic_cast<RangedAudioParameter*> (param))
            if (! isPersonal (p->paramID))
            {
                auto* e = xml.createNewChildElement ("PARAM");
                e->setAttribute ("id", p->paramID);
                e->setAttribute ("value", static_cast<double> (p->convertFrom0to1 (p->getValue())));
            }
    if (! xml.writeTo (file)) return false;
    current = file.getFileNameWithoutExtension();
    return true;
}

bool PresetManager::deleteUser (const String& name)
{
    const auto file = fileFor (name);
    return file.existsAsFile() && file.moveToTrash();
}

void PresetManager::step (int delta)
{
    const auto f = factoryNames(), u = userNames();
    const int total = f.size() + u.size();
    int at = u.indexOf (current);
    at = at >= 0 ? at + f.size() : f.indexOf (current);
    at = at < 0 ? (delta > 0 ? 0 : total - 1) : (at + delta + total) % total;
    if (at < f.size()) loadFactory (at);
    else loadUser (u[at - f.size()]);
}
