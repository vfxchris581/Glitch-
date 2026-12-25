#include "PresetManager.h"
#include "PluginParameters.h"

using namespace juce;

namespace
{
struct Value { const char* id; float value; };
struct CurveValue { int curve; const char* what; float value; };
struct Drawing { int curve; pllglitch::Curve shape; };

// Anything not listed is at its default.
struct Factory
{
    const char* name;
    std::vector<Value> values;
    std::vector<CurveValue> curveValues {};
    std::vector<Drawing> drawings {};
    std::optional<pllglitch::ChopPattern> pattern {};
};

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

        // Chop, plate and curves
        { "Chopped Plate",      { { ids::glitch, 0.15f }, { ids::chopOn, 1 }, { ids::chopPattern, 5 }, { ids::chopDivision, 9 }, { ids::chopGate, 0.6f },
                                  { ids::plateOn, 1 }, { ids::chopSend, 0.75f }, { ids::plateLevel, 0.55f }, { ids::plateDecay, 3.2f }, { ids::platePreDelay, 18 } } },
        { "Breakdown Gate",     { { ids::route, 1 }, { ids::glitch, 0.30f }, { ids::confusion, 0.25f }, { ids::chopOn, 1 }, { ids::chopPattern, 12 },
                                  { ids::chopDivision, 9 }, { ids::chopGate, 0.8f }, { ids::chopSmooth, 0.0f } },
                                {}, {}, pllglitch::ChopPattern { 1, 0, 1, 1,  0, 0, 1, 0,  1, 1, 0, 1,  0, 1, 0, 0 } },
        { "Drawn Siren",        { { ids::originalMode, 0 }, { ids::mix, 0.65f }, { ids::glitch, 0.20f } },
                                { { 0, ids::on, 1 }, { 0, ids::destination, 2 }, { 0, ids::amount, 0.5f }, { 0, ids::length, 5 } },
                                { { 0, pllglitch::Curve::shape (11) } } },
        { "Harmonic Staircase", { { ids::glitch, 0.12f }, { ids::chopOn, 1 }, { ids::chopDivision, 9 }, { ids::chopGate, 0.7f }, { ids::chopDepth, 0.8f } },
                                { { 1, ids::on, 1 }, { 1, ids::destination, 1 }, { 1, ids::amount, 0.7f }, { 1, ids::length, 5 } },
                                { { 1, pllglitch::Curve::shape (8) } } },
        { "Glitch Swell",       { { ids::confusion, 0.35f }, { ids::lockUp, 0.25f }, { ids::frequency, 1 }, { ids::plateOn, 1 }, { ids::plateSend, 0.45f }, { ids::plateDecay, 4.5f } },
                                { { 2, ids::on, 1 }, { 2, ids::destination, 3 }, { 2, ids::length, 6 },
                                  { 3, ids::on, 1 }, { 3, ids::destination, 5 }, { 3, ids::length, 6 }, { 3, ids::amount, 0.6f }, { 3, ids::direction, 1 } },
                                { { 2, pllglitch::Curve::shape (5) }, { 3, pllglitch::Curve::shape (5) } } },
        { "Accelerator",        { { ids::glitch, 0.25f }, { ids::chopOn, 1 }, { ids::plateOn, 1 }, { ids::chopSend, 0.5f }, { ids::plateDecay, 1.6f } },
                                { { 3, ids::on, 1 }, { 3, ids::destination, 6 }, { 3, ids::length, 6 } },
                                { { 3, pllglitch::Curve ({ { 0, 0.23 }, { 1, 0.85, -0.4, -0.05 } }) } } },
        { "Ghost Note",         { { ids::originalMode, 0 }, { ids::mix, 0.55f }, { ids::shape, -0.4f }, { ids::plateOn, 1 }, { ids::plateSend, 0.6f }, { ids::plateDecay, 6.0f }, { ids::plateLevel, 0.6f } },
                                { { 0, ids::on, 1 }, { 0, ids::destination, 0 }, { 0, ids::amount, 0.55f }, { 0, ids::length, 7 }, { 0, ids::direction, 2 } },
                                { { 0, pllglitch::Curve::shape (12) } } },
    };
    return presets;
}

bool isPersonal (const String& id) { return id == ids::inputGain || id == ids::bypass; }
}

PresetManager::PresetManager (AudioProcessorValueTreeState& s, CurveStore& c, File f) : state (s), curves (c), userFolder (std::move (f)), current (factory()[0].name) {}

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
        for (auto& v : preset.curveValues) if (p.paramID == ids::curve (v.curve, v.what)) return p.convertTo0to1 (v.value);
        return p.getDefaultValue();
    });
    CurveStore::Contents drawings;
    for (auto& d : preset.drawings) drawings.curves[static_cast<size_t> (d.curve)] = d.shape;
    if (preset.pattern) drawings.pattern = *preset.pattern;
    curves.setContents (drawings);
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
    curves.restoreFromXml (*xml);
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
    curves.addToXml (xml);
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
