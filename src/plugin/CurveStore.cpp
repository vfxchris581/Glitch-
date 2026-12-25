#include "CurveStore.h"
#include "PresetManager.h"

using namespace juce;
using pllglitch::Curve;

CurveStore::CurveStore (pllglitch::EffectChain& c) : chain (c) { setContents ({}); }

Curve CurveStore::curve (int i) const
{
    const ScopedLock sl (lock);
    return curves[static_cast<size_t> (i)];
}

void CurveStore::setCurve (int i, const Curve& c)
{
    const ScopedLock sl (lock);         // also keeps the exchange down to one writer
    curves[static_cast<size_t> (i)] = c;
    chain.setCurve (i, c);
    ++changes;
}

void CurveStore::setStep (int i, float level)
{
    pattern[static_cast<size_t> (i)] = jlimit (0.0f, 1.0f, level);
    ++changes;
}

pllglitch::ChopPattern CurveStore::customPattern() const noexcept
{
    pllglitch::ChopPattern p;
    for (size_t i = 0; i < p.size(); ++i) p[i] = pattern[i].load (std::memory_order_relaxed);
    return p;
}

CurveStore::Contents CurveStore::contents() const
{
    const ScopedLock sl (lock);
    return { curves, customPattern() };
}

void CurveStore::setContents (const Contents& c)
{
    const ScopedLock sl (lock);
    for (int i = 0; i < pllglitch::numCurves; ++i) setCurve (i, c.curves[static_cast<size_t> (i)]);
    for (int i = 0; i < pllglitch::chopSteps; ++i) setStep (i, c.pattern[static_cast<size_t> (i)]);
}

String CurveStore::toText (const Curve& c)
{
    StringArray out;
    for (auto& n : c.nodes())
    {
        StringArray v;
        for (double d : { n.x, n.y, n.inX, n.inY, n.outX, n.outY }) v.add (String (d, 10));
        out.add (v.joinIntoString (" "));
    }
    return out.joinIntoString (";");
}

std::optional<Curve> CurveStore::fromText (const String& text)
{
    const auto parts = StringArray::fromTokens (text, ";", {});
    if (parts.size() < 2 || parts.size() > static_cast<int> (Curve::maxNodes)) return {};
    std::vector<pllglitch::CurveNode> nodes;
    for (auto& part : parts)
    {
        const auto v = StringArray::fromTokens (part, " ", {});
        if (v.size() != 6) return {};
        for (auto& s : v) if (s.isEmpty() || ! s.containsOnly ("0123456789+-.eE")) return {};
        nodes.push_back ({ v[0].getDoubleValue(), v[1].getDoubleValue(), v[2].getDoubleValue(), v[3].getDoubleValue(), v[4].getDoubleValue(), v[5].getDoubleValue() });
    }
    return Curve (std::move (nodes));
}

void CurveStore::addToXml (XmlElement& parent) const
{
    const auto c = contents();
    for (int i = 0; i < pllglitch::numCurves; ++i)
    {
        auto* e = parent.createNewChildElement ("CURVE");
        e->setAttribute ("index", i);
        e->setAttribute ("nodes", toText (c.curves[static_cast<size_t> (i)]));
    }
    StringArray steps;
    for (float s : c.pattern) steps.add (String (s, 4));
    parent.createNewChildElement ("CHOP_PATTERN")->setAttribute ("steps", steps.joinIntoString (" "));
}

void CurveStore::restoreFromXml (const XmlElement& parent)
{
    Contents c;
    for (auto* e : parent.getChildWithTagNameIterator ("CURVE"))
    {
        const int i = e->getIntAttribute ("index", -1);
        if (auto curve = fromText (e->getStringAttribute ("nodes")); curve && isPositiveAndBelow (i, pllglitch::numCurves))
            c.curves[static_cast<size_t> (i)] = *curve;
    }
    if (auto* e = parent.getChildByName ("CHOP_PATTERN"))
    {
        const auto steps = StringArray::fromTokens (e->getStringAttribute ("steps"), " ", {});
        if (steps.size() == pllglitch::chopSteps)
            for (int i = 0; i < steps.size(); ++i)
                if (const float v = steps[i].getFloatValue(); std::isfinite (v)) c.pattern[static_cast<size_t> (i)] = jlimit (0.0f, 1.0f, v);
    }
    setContents (c);
}

//==============================================================================
File ShapeLibrary::defaultFolder() { return PresetManager::defaultFolder().getSiblingFile ("Shapes"); }

StringArray ShapeLibrary::names() const
{
    StringArray n;
    for (auto& f : folder.findChildFiles (File::findFiles, false, String ("*") + fileExtension)) n.add (f.getFileNameWithoutExtension());
    n.sortNatural();
    return n;
}

File ShapeLibrary::fileFor (const String& name) const
{
    const auto legal = File::createLegalFileName (name.trim());
    return legal.isEmpty() ? File() : folder.getChildFile (legal + fileExtension);
}

bool ShapeLibrary::exportTo (const File& f, const Curve& c)
{
    XmlElement xml ("PLLGLITCH_CURVE");
    xml.setAttribute ("version", 1);
    xml.setAttribute ("nodes", CurveStore::toText (c));
    return xml.writeTo (f);
}

std::optional<Curve> ShapeLibrary::importFrom (const File& f)
{
    // The largest curve is well under 100 kB. Anything huge is some other file.
    if (! f.existsAsFile() || f.getSize() > 1 << 20) return {};
    const auto xml = parseXML (f);
    if (xml == nullptr || ! xml->hasTagName ("PLLGLITCH_CURVE")) return {};
    return CurveStore::fromText (xml->getStringAttribute ("nodes"));
}

bool ShapeLibrary::save (const String& name, const Curve& c) const
{
    const auto f = fileFor (name);
    return f != File() && folder.createDirectory().wasOk() && exportTo (f, c);
}

std::optional<Curve> ShapeLibrary::load (const String& name) const { return importFrom (fileFor (name)); }

bool ShapeLibrary::remove (const String& name) const
{
    const auto f = fileFor (name);
    return f.existsAsFile() && f.moveToTrash();
}
