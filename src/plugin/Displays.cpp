#include "Displays.h"

using namespace juce;

void LevelMeter::push (float peak)
{
    const float now = Decibels::gainToDecibels (peak, -100.0f);
    const float next = jmax (now, db - 0.9f);
    if (peak >= 1.0f) clipped = true;
    if (std::abs (next - db) > 0.05f || peak >= 1.0f) { db = next; repaint(); }
}

void LevelMeter::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (colours::dim);
    g.setFont (FontOptions (12.0f));
    g.drawText (name, r.removeFromBottom (18.0f), Justification::centred);
    const auto lamp = r.removeFromTop (8.0f).withSizeKeepingCentre (14.0f, 6.0f);
    g.setColour (clipped ? colours::held : colours::line);
    g.fillRoundedRectangle (lamp, 2.0f);
    r.removeFromTop (4.0f);

    const auto bar = r.withSizeKeepingCentre (14.0f, r.getHeight());
    g.setColour (colours::well);
    g.fillRoundedRectangle (bar, 3.0f);
    const float level = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    g.setColour (db > -3.0f ? colours::slipping : colours::text.withAlpha (0.85f));
    g.fillRoundedRectangle (bar.withTop (bar.getBottom() - bar.getHeight() * level), 3.0f);
    g.setColour (colours::line);
    for (float mark : { -12.0f, -24.0f, -36.0f, -48.0f })
        g.fillRect (bar.getX(), bar.getY() + bar.getHeight() * -mark / 60.0f, bar.getWidth(), 1.0f);
}

Colour LoopTrace::colourFor (State s)
{
    switch (s)
    {
        case State::locked:   return colours::locked;
        case State::slipping: return colours::slipping;
        case State::held:     return colours::held;
        case State::idle:     break;
    }
    return colours::knobEdge;
}

void LoopTrace::push (float hz, State s)
{
    points[head] = { hz, s };
    head = (head + 1) % points.size();
    repaint();
}

void LoopTrace::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (colours::well);
    g.fillRoundedRectangle (r, 5.0f);

    const auto plot = r.reduced (10.0f, 8.0f).withTrimmedLeft (22.0f);
    auto y = [&plot] (float hz) { return plot.getBottom() - plot.getHeight() * jlimit (0.0f, 1.0f, std::log2 (jmax (hz, 1.0f) / 40.0f) / 5.2f); };
    g.setFont (FontOptions (11.0f));
    const std::pair<const char*, float> marks[] { { "E2", 82.41f }, { "E4", 329.63f }, { "E6", 1318.5f } };
    for (const auto& m : marks)
    {
        g.setColour (colours::panel.brighter (0.05f));
        g.fillRect (plot.getX(), y (m.second), plot.getWidth(), 1.0f);
        g.setColour (colours::dim);
        g.drawText (m.first, Rectangle<float> (r.getX() + 6.0f, y (m.second) - 7.0f, 24.0f, 14.0f), Justification::centredLeft);
    }

    const float dx = plot.getWidth() / static_cast<float> (points.size() - 1);
    for (size_t i = 1; i < points.size(); ++i)
    {
        const auto& a = points[(head + i - 1) % points.size()];
        const auto& b = points[(head + i) % points.size()];
        if (a.state == State::idle || b.state == State::idle) continue;
        g.setColour (colourFor (b.state));
        g.drawLine (plot.getX() + dx * static_cast<float> (i - 1), y (a.hz), plot.getX() + dx * static_cast<float> (i), y (b.hz), 2.0f);
    }
}
