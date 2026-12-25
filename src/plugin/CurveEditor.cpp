#include "CurveEditor.h"

using namespace juce;
using pllglitch::Curve;
using pllglitch::Destination;

static String noteName (double hz)
{
    const double n = 69.0 + 12.0 * std::log2 (hz / 440.0);
    return MidiMessage::getMidiNoteName (jlimit (0, 127, roundToInt (n)), true, true, 4);
}

CurveEditor::CurveEditor (PllGlitchProcessor& p) : processor (p)
{
    setTitle ("Curve canvas");
    setWantsKeyboardFocus (true);
    setTool (Tool::draw);
    curve = processor.curves.curve (0);
}

void CurveEditor::setCurveIndex (int i)
{
    index = i;
    selected = -1;
    curve = processor.curves.curve (i);
    repaint();
}

void CurveEditor::setTool (Tool t)
{
    current = t;
    selected = -1;
    setMouseCursor (t == Tool::points ? MouseCursor::NormalCursor : MouseCursor::CrosshairCursor);
    repaint();
}

Destination CurveEditor::destination (int c) const
{
    return static_cast<Destination> (roundToInt (processor.state.getRawParameterValue (ids::curve (c, ids::destination))->load()));
}

bool CurveEditor::chopSynced() const { return processor.state.getRawParameterValue (ids::chopSync)->load() > 0.5f; }

//==============================================================================
Rectangle<float> CurveEditor::plot() const { return getLocalBounds().toFloat().withTrimmedLeft (54.0f).withTrimmedRight (8.0f).withTrimmedTop (10.0f).withTrimmedBottom (12.0f); }

Point<float> CurveEditor::toScreen (double x, double y) const
{
    const auto r = plot();
    return { r.getX() + static_cast<float> ((x - from) / (to - from)) * r.getWidth(), r.getBottom() - static_cast<float> (y) * r.getHeight() };
}

Point<double> CurveEditor::toCurve (Point<float> p) const
{
    const auto r = plot();
    return { jlimit (0.0, 1.0, from + (to - from) * static_cast<double> ((p.x - r.getX()) / r.getWidth())),
             jlimit (0.0, 1.0, static_cast<double> ((r.getBottom() - p.y) / r.getHeight())) };
}

void CurveEditor::zoomAbout (double x, float factor)
{
    const double span = jlimit (1.0 / 64.0, 1.0, (to - from) / static_cast<double> (factor));
    const double at = (x - from) / (to - from);
    from = jlimit (0.0, 1.0 - span, x - at * span);
    to = from + span;
    repaint();
}

void CurveEditor::zoomBy (float factor) { zoomAbout (0.5 * (from + to), factor); }
void CurveEditor::showAll() { from = 0.0; to = 1.0; repaint(); }

//==============================================================================
std::vector<CurveEditor::Mark> CurveEditor::marks() const
{
    std::vector<Mark> m;
    switch (destination (index))
    {
        case Destination::reference:
            for (int o = 0; o <= 5; ++o) m.push_back ({ o / 5.0, noteName (pllglitch::referenceHzFor (o / 5.0)) });
            break;
        case Destination::multiplier:
            for (int o = 0; o <= 5; ++o) m.push_back ({ o / 5.0, "x" + String (2 << o) });
            break;
        case Destination::pitch:
            for (int o = -2; o <= 2; ++o) m.push_back ({ 0.5 + o * 0.25, (o > 0 ? "+" : "") + String (o * 12) });
            break;
        case Destination::chopRate:
            if (chopSynced())
                for (int d = 0; d < pllglitch::numChopDivisions; d += 1)
                    m.push_back ({ static_cast<double> (d) / (pllglitch::numChopDivisions - 1), pllglitch::chopDivisions[d].name });
            else
                for (double hz : { 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0 }) m.push_back ({ std::log (hz / 0.25) / std::log (160.0), String (hz, hz < 1 ? 1 : 0) + " Hz" });
            break;
        case Destination::glitch: case Destination::confusion: case Destination::lockUp: case Destination::chopDepth:
            for (int q = 0; q <= 4; ++q) m.push_back ({ q / 4.0, String (q * 25) + " %" });
            break;
    }
    return m;
}

double CurveEditor::snapY (double y) const
{
    if (! snap) return y;
    switch (destination (index))
    {
        case Destination::reference:  return std::round (y * 60.0) / 60.0;                      // semitones
        case Destination::pitch:      return std::round (y * 48.0) / 48.0;
        case Destination::multiplier: return (std::log2 (static_cast<double> (pllglitch::multiplierFor (y))) - 1.0) / 5.0;      // whole harmonics
        case Destination::chopRate:
            if (chopSynced()) return pllglitch::chopDivisionFor (y) / static_cast<double> (pllglitch::numChopDivisions - 1);
            break;
        case Destination::glitch: case Destination::confusion: case Destination::lockUp: case Destination::chopDepth: break;
    }
    return std::round (y * 20.0) / 20.0;
}

double CurveEditor::snapX (double x) const { return snap ? std::round (x * columns) / columns : x; }

String CurveEditor::describe (double y) const
{
    switch (destination (index))
    {
        case Destination::reference:  { const double hz = pllglitch::referenceHzFor (y); return noteName (hz) + "  " + String (hz, 1) + " Hz"; }
        case Destination::multiplier: return "x" + String (pllglitch::multiplierFor (y));
        case Destination::pitch:      { const double s = pllglitch::semitonesFor (y); return (s > 0.05 ? "+" : "") + String (s, 1) + " semitones"; }
        case Destination::chopRate:   return chopSynced() ? String (pllglitch::chopDivisions[pllglitch::chopDivisionFor (y)].name) : String (pllglitch::chopRateFor (y), 2) + " Hz";
        case Destination::glitch: case Destination::confusion: case Destination::lockUp: case Destination::chopDepth: break;
    }
    return String (roundToInt (y * 100.0)) + " %";
}

//==============================================================================
void CurveEditor::paint (Graphics& g)
{
    g.setColour (colours::well);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 5.0f);
    const auto r = plot();

    g.setFont (FontOptions (12.0f));
    const auto lines = marks();
    float lastText = 1.0e6f;
    for (auto& m : lines)
    {
        const float y = toScreen (0, m.y).y;
        g.setColour (colours::line.withAlpha (0.8f));
        g.fillRect (r.getX(), y, r.getWidth(), 1.0f);
        if (lastText - y > 13.0f) { g.setColour (colours::dim); g.drawText (m.text, Rectangle<float> (4.0f, y - 8.0f, 46.0f, 16.0f), Justification::centredRight); lastText = y; }
    }
    for (int c = 0; c <= columns; ++c)
    {
        const double x = static_cast<double> (c) / columns;
        if (x < from - 1e-9 || x > to + 1e-9) continue;
        const bool strong = columns % 3 == 0 ? c % 3 == 0 : c % 4 == 0;
        g.setColour (colours::line.withAlpha (strong ? 0.9f : 0.4f));
        g.fillRect (toScreen (x, 0).x, r.getY(), 1.0f, r.getHeight());
    }

    const Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (r.expanded (5.0f).toNearestInt());

    auto trace = [&] (const Curve& c, Colour colour, float thickness)
    {
        Path p;
        const int steps = jmax (2, roundToInt (r.getWidth()));
        for (int i = 0; i <= steps; ++i)
        {
            const double x = from + (to - from) * i / steps;
            const auto s = toScreen (x, c.evaluate (x));
            if (i == 0) p.startNewSubPath (s); else p.lineTo (s);
        }
        g.setColour (colour);
        g.strokePath (p, PathStrokeType (thickness, PathStrokeType::curved));
    };
    auto isOn = [this] (int c) { return processor.state.getRawParameterValue (ids::curve (c, ids::on))->load() > 0.5f; };
    for (int c = 0; c < pllglitch::numCurves; ++c)
        if (c != index && isOn (c)) trace (processor.curves.curve (c), colours::curve (c).withAlpha (0.28f), 1.5f);

    const auto ink = colours::curve (index);
    trace (curve, isOn (index) ? ink : ink.withMultipliedSaturation (0.35f).withAlpha (0.7f), 2.5f);

    if (current != Tool::draw)
        for (size_t i = 0; i < curve.nodes().size(); ++i)
        {
            const auto& n = curve.nodes()[i];
            const auto p = toScreen (n.x, n.y);
            if (static_cast<int> (i) == selected)
                for (int side = 0; side < 2; ++side)
                {
                    const double hx = side ? n.outX : n.inX, hy = side ? n.outY : n.inY;
                    if (std::abs (hx) + std::abs (hy) < 1e-9) continue;
                    const auto h = toScreen (n.x + hx, n.y + hy);
                    g.setColour (colours::dim);
                    g.drawLine ({ p, h }, 1.0f);
                    g.setColour (colours::text);
                    g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre (h));
                }
            const auto box = Rectangle<float> (9.0f, 9.0f).withCentre (p);
            g.setColour (static_cast<int> (i) == selected ? colours::text : colours::well);
            g.fillRect (box);
            g.setColour (ink);
            g.drawRect (box, 1.5f);
        }

    if (isOn (index))
    {
        const double x = static_cast<double> (playheads[index]);
        const auto p = toScreen (x, curve.evaluate (x));
        g.setColour (colours::text.withAlpha (0.35f));
        g.fillRect (p.x, r.getY(), 1.0f, r.getHeight());
        g.setColour (colours::text);
        g.fillEllipse (Rectangle<float> (8.0f, 8.0f).withCentre (p));
    }

    if (hover)
    {
        const auto at = toCurve (*hover);
        const auto text = describe (snapY (at.y));
        auto box = Rectangle<float> (static_cast<float> (text.length()) * 7.0f + 16.0f, 20.0f).withPosition (hover->x + 14.0f, hover->y - 26.0f);
        box = box.constrainedWithin (r);
        g.setColour (colours::panel);
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (colours::text);
        g.setFont (FontOptions (13.0f));
        g.drawText (text, box, Justification::centred);
    }
}

void CurveEditor::refresh()
{
    bool dirty = false;
    if (! busy && version != processor.curves.version())
    {
        version = processor.curves.version();
        curve = processor.curves.curve (index);
        if (selected >= static_cast<int> (curve.nodes().size())) selected = -1;
        dirty = true;
    }
    for (int c = 0; c < pllglitch::numCurves; ++c)
    {
        const float p = processor.display.curvePosition[static_cast<size_t> (c)].load();
        if (c == index && std::abs (p - playheads[c]) > 0.0005f) dirty = true;
        playheads[c] = p;
    }
    String settings;
    for (int c = 0; c < pllglitch::numCurves; ++c) settings << static_cast<int> (destination (c)) << processor.state.getRawParameterValue (ids::curve (c, ids::on))->load();
    settings << (chopSynced() ? "s" : "f");
    if (settings != shownSettings) { shownSettings = settings; dirty = true; }
    if (dirty && isShowing()) repaint();
}

//==============================================================================
void CurveEditor::commit (const Curve& c)
{
    curve = c;
    processor.curves.setCurve (index, c);
    version = processor.curves.version();
    repaint();
}

void CurveEditor::replace (const Curve& c)
{
    processor.history.remember();
    selected = -1;
    commit (c);
}

CurveEditor::Grab CurveEditor::grabAt (Point<float> p) const
{
    // Handles of the selected node first: they can sit on top of other nodes.
    if (isPositiveAndBelow (selected, static_cast<int> (curve.nodes().size())))
    {
        const auto& n = curve.nodes()[static_cast<size_t> (selected)];
        if (std::abs (n.outX) + std::abs (n.outY) > 1e-9 && toScreen (n.x + n.outX, n.y + n.outY).getDistanceFrom (p) < 8.0f) return { Part::handleOut, selected };
        if (std::abs (n.inX) + std::abs (n.inY) > 1e-9 && toScreen (n.x + n.inX, n.y + n.inY).getDistanceFrom (p) < 8.0f) return { Part::handleIn, selected };
    }
    Grab best;
    float nearest = 10.0f;
    for (size_t i = 0; i < curve.nodes().size(); ++i)
    {
        const float d = toScreen (curve.nodes()[i].x, curve.nodes()[i].y).getDistanceFrom (p);
        if (d < nearest) { nearest = d; best = { Part::node, static_cast<int> (i) }; }
    }
    return best;
}

// Freehand. With snap on, the stroke fills whole grid cells with whole steps, so a scribble becomes a staircase.
void CurveEditor::strokeTo (Point<double> p)
{
    auto c = before;
    if (snap)
    {
        const double cell = jlimit (0.0, columns - 1.0, std::floor (p.x * columns));
        // A fast stroke skips cells between two events. Fill those as well.
        const double last = stroke.empty() ? cell : stroke.back().x;
        const double step = cell > last ? 1.0 : -1.0;
        for (double k = last + step; std::abs (cell - last) > 1.5 && std::abs (k - cell) > 0.5; k += step) stroke.push_back ({ k, snapY (p.y) });
        stroke.push_back ({ cell, snapY (p.y) });
        for (auto& s : stroke) c.fill (s.x / columns, (s.x + 1.0) / columns, s.y);
    }
    else
    {
        stroke.push_back ({ p.x, p.y });
        c.draw (stroke);
    }
    commit (c);
}

void CurveEditor::mouseMove (const MouseEvent& e) { hover = e.position; repaint(); }

void CurveEditor::mouseDown (const MouseEvent& e)
{
    grabKeyboardFocus();
    const auto at = toCurve (e.position);
    grab = {};
    stroke.clear();

    if (e.mods.isPopupMenu())
    {
        if (const auto g = grabAt (e.position); g.what == Part::node && current != Tool::draw) { selected = g.node; nodeMenu (g.node); repaint(); }
        return;
    }

    if (current == Tool::points)
    {
        grab = grabAt (e.position);
        if (grab.what == Part::nothing) { selected = -1; repaint(); return; }
        selected = grab.node;
    }
    before = curve;
    processor.history.remember();
    busy = true;

    if (current == Tool::draw) strokeTo (at);
    else if (current == Tool::bezier)
    {
        // Pen: press sets a point, dragging pulls its handles.
        if (const auto g = grabAt (e.position); g.what == Part::node) selected = g.node;
        else
        {
            auto c = curve;
            selected = c.insert (snapX (at.x), snapY (at.y));
            if (selected >= 0) { c.makeCorner (selected); commit (c); }
        }
        grab = { Part::handleOut, selected };
    }
    repaint();
}

void CurveEditor::mouseDrag (const MouseEvent& e)
{
    hover = e.position;
    if (! busy) return;
    const auto at = toCurve (e.position);
    if (current == Tool::draw) { strokeTo (at); return; }
    if (grab.node < 0) return;

    auto c = curve;
    const auto n = c.nodes()[static_cast<size_t> (grab.node)];
    if (grab.what == Part::node) c.move (grab.node, snapX (at.x), snapY (at.y));
    else
    {
        double dx = at.x - n.x, dy = at.y - n.y;
        bool outgoing = grab.what == Part::handleOut;
        if (current == Tool::bezier && dx < 0.0) { dx = -dx; dy = -dy; }       // the pen may be pulled either way
        c.setHandle (grab.node, outgoing, dx, dy, ! e.mods.isAltDown());
    }
    commit (c);
}

void CurveEditor::mouseUp (const MouseEvent&)
{
    if (! busy) return;
    busy = false;
    stroke.clear();
    if (curve == before) processor.history.forgetLast();
    repaint();
}

void CurveEditor::mouseDoubleClick (const MouseEvent& e)
{
    if (current != Tool::points) return;
    auto c = curve;
    if (const auto g = grabAt (e.position); g.what == Part::node)
    {
        const auto& n = c.nodes()[static_cast<size_t> (g.node)];
        if (std::abs (n.inX) + std::abs (n.outX) > 1e-9) c.makeCorner (g.node); else c.makeSmooth (g.node);
        selected = g.node;
    }
    else
    {
        const auto at = toCurve (e.position);
        const int i = c.insert (snapX (at.x), snapY (at.y));
        if (i >= 0) c.makeSmooth (i);
        selected = i;
    }
    processor.history.remember();
    commit (c);
}

void CurveEditor::nodeMenu (int node)
{
    PopupMenu m;
    auto edit = [safe = SafePointer<CurveEditor> (this), node] (void (Curve::*action) (int))
    {
        if (safe == nullptr) return;
        auto c = safe->curve;
        (c.*action) (node);
        safe->processor.history.remember();
        safe->commit (c);
    };
    m.addItem ("Smooth", [edit] { edit (&Curve::makeSmooth); });
    m.addItem ("Corner", [edit] { edit (&Curve::makeCorner); });
    m.addItem ("Delete", node > 0 && node + 1 < static_cast<int> (curve.nodes().size()), false, [edit] { edit (&Curve::remove); });
    m.showMenuAsync (PopupMenu::Options().withMousePosition());
}

void CurveEditor::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    if (e.mods.isCtrlDown() || e.mods.isCommandDown()) { zoomAbout (toCurve (e.position).x, std::exp (w.deltaY * 1.5f)); return; }
    const float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY;
    const double span = to - from;
    from = jlimit (0.0, 1.0 - span, from - static_cast<double> (d) * span * 0.6);
    to = from + span;
    repaint();
}

void CurveEditor::mouseMagnify (const MouseEvent& e, float factor) { zoomAbout (toCurve (e.position).x, factor); }

bool CurveEditor::keyPressed (const KeyPress& k)
{
    if (current == Tool::draw || ! isPositiveAndBelow (selected, static_cast<int> (curve.nodes().size()))) return false;
    auto c = curve;
    const auto n = c.nodes()[static_cast<size_t> (selected)];
    const double sx = snap ? 1.0 / columns : 0.002, sy = snap ? 1.0 / 48.0 : 0.005;
    if (k == KeyPress::deleteKey || k == KeyPress::backspaceKey) { c.remove (selected); selected = -1; }
    else if (k == KeyPress::leftKey)  c.move (selected, n.x - sx, n.y);
    else if (k == KeyPress::rightKey) c.move (selected, n.x + sx, n.y);
    else if (k == KeyPress::upKey)    c.move (selected, n.x, n.y + sy);
    else if (k == KeyPress::downKey)  c.move (selected, n.x, n.y - sy);
    else return false;
    processor.history.remember();
    commit (c);
    return true;
}
