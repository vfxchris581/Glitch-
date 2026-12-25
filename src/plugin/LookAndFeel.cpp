#include "LookAndFeel.h"

using namespace juce;

PedalLookAndFeel::PedalLookAndFeel()
{
    setColour (Slider::textBoxTextColourId, colours::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxHighlightColourId, colours::locked.withAlpha (0.35f));
    setColour (Label::textColourId, colours::text);
    setColour (TextButton::textColourOffId, colours::text);
    setColour (TextButton::textColourOnId, colours::chassis);
    setColour (ComboBox::backgroundColourId, colours::well);
    setColour (ComboBox::outlineColourId, colours::line);
    setColour (ComboBox::textColourId, colours::text);
    setColour (ComboBox::arrowColourId, colours::dim);
    setColour (PopupMenu::backgroundColourId, colours::panel);
    setColour (PopupMenu::textColourId, colours::text);
    setColour (PopupMenu::highlightedBackgroundColourId, colours::line);
    setColour (PopupMenu::highlightedTextColourId, colours::text);
    setColour (PopupMenu::headerTextColourId, colours::dim);
    setColour (TooltipWindow::backgroundColourId, colours::well);
    setColour (TooltipWindow::textColourId, colours::text);
    setColour (TooltipWindow::outlineColourId, colours::line);
    setColour (AlertWindow::backgroundColourId, colours::panel);
    setColour (AlertWindow::textColourId, colours::text);
    setColour (AlertWindow::outlineColourId, colours::line);
    setColour (TextEditor::backgroundColourId, colours::well);
    setColour (TextEditor::textColourId, colours::text);
    setColour (TextEditor::outlineColourId, colours::line);
    setColour (TextEditor::focusedOutlineColourId, colours::locked);
}

void PedalLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider& s)
{
    const auto area = Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f);
    const float r = jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const float angle = start + pos * (end - start);
    const float a = s.isEnabled() ? 1.0f : 0.35f;
    const float track = jmax (2.5f, r * 0.055f);
    const bool stepped = s.getProperties().contains ("positions");

    if (stepped)
    {
        const auto labels = StringArray::fromTokens (s.getProperties()["positions"].toString(), " ", {});
        const int n = labels.size();
        g.setFont (FontOptions (r * 0.17f, Font::bold));
        for (int i = 0; i < n; ++i)
        {
            const float t = start + (end - start) * static_cast<float> (i) / static_cast<float> (n - 1);
            const bool on = i == roundToInt (pos * static_cast<float> (n - 1));
            const auto p = c.getPointOnCircumference (r * 0.92f, t);
            g.setColour ((on ? colours::text : colours::dim.withMultipliedAlpha (0.75f)).withMultipliedAlpha (a));
            g.drawText (labels[i], Rectangle<float> (r * 0.3f, r * 0.2f).withCentre (p), Justification::centred);
        }
    }
    else
    {
        Path ring, value;
        ring.addCentredArc (c.x, c.y, r - track, r - track, 0, start, end, true);
        g.setColour (colours::line.withMultipliedAlpha (a));
        g.strokePath (ring, PathStrokeType (track, PathStrokeType::curved, PathStrokeType::butt));

        const float zero = s.getMinimum() < 0 && s.getMaximum() > 0
            ? start + static_cast<float> (s.valueToProportionOfLength (0.0)) * (end - start) : start;
        value.addCentredArc (c.x, c.y, r - track, r - track, 0, zero, angle, true);
        g.setColour (colours::text.withMultipliedAlpha (a));
        g.strokePath (value, PathStrokeType (track, PathStrokeType::curved, PathStrokeType::butt));
    }

    const float k = stepped ? r * 0.76f : r - track * 3.4f;
    const auto body = Rectangle<float> (k * 2, k * 2).withCentre (c);
    g.setColour (colours::well.withMultipliedAlpha (a));
    g.fillEllipse (body.expanded (1.5f).translated (0, 1.5f));
    g.setColour (colours::knob.withMultipliedAlpha (a));
    g.fillEllipse (body);
    g.setColour (colours::knobEdge.withMultipliedAlpha (a));
    g.drawEllipse (body.reduced (0.75f), 1.5f);

    Path pointer;
    const float pw = jmax (2.5f, k * 0.09f);
    pointer.addRoundedRectangle (-pw * 0.5f, -k * 0.92f, pw, k * 0.5f, pw * 0.5f);
    g.setColour (colours::text.withMultipliedAlpha (a));
    g.fillPath (pointer, AffineTransform::rotation (angle).translated (c));

    if (s.hasKeyboardFocus (false))
    {
        g.setColour (colours::locked);
        g.drawEllipse (body.expanded (2.0f), 1.5f);
    }
}

void PedalLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool)
{
    const float a = b.isEnabled() ? 1.0f : 0.35f;
    const auto sw = Rectangle<float> (4.0f, static_cast<float> (b.getHeight()) * 0.5f - 8.0f, 30.0f, 16.0f);
    g.setColour ((b.getToggleState() ? colours::locked.withMultipliedAlpha (0.85f) : colours::well).withMultipliedAlpha (a));
    g.fillRoundedRectangle (sw, 8.0f);
    g.setColour ((over || b.hasKeyboardFocus (false) ? colours::dim : colours::knobEdge).withMultipliedAlpha (a));
    g.drawRoundedRectangle (sw, 8.0f, 1.0f);
    g.setColour ((b.getToggleState() ? colours::chassis : colours::dim).withMultipliedAlpha (a));
    g.fillEllipse (Rectangle<float> (10.0f, 10.0f).withCentre ({ b.getToggleState() ? sw.getRight() - 8.0f : sw.getX() + 8.0f, sw.getCentreY() }));
    g.setColour (colours::text.withMultipliedAlpha (a));
    g.setFont (FontOptions (14.0f));
    g.drawText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft (42), Justification::centredLeft);
}

void PedalLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const float a = b.isEnabled() ? 1.0f : 0.35f;
    g.setColour ((b.getToggleState() ? colours::text : down ? colours::line : colours::knob).withMultipliedAlpha (a));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour ((over || b.hasKeyboardFocus (false) ? colours::dim : colours::knobEdge).withMultipliedAlpha (a));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
}
