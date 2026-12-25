#include "RhythmPage.h"

using namespace juce;

StepGrid::StepGrid (PllGlitchProcessor& p) : processor (p)
{
    setTitle ("Chop steps");
    setTooltip ("Click a step to switch it, or drag to set its level. Changing a built-in pattern turns it into your own Custom pattern.");
}

pllglitch::ChopPattern StepGrid::shown() const
{
    const int i = roundToInt (processor.state.getRawParameterValue (ids::chopPattern)->load());
    return i < pllglitch::numChopPatterns ? pllglitch::chopPatterns[i].steps : processor.curves.customPattern();
}

void StepGrid::refresh()
{
    const int s = processor.display.chopStep.load(), v = processor.curves.version(), i = roundToInt (processor.state.getRawParameterValue (ids::chopPattern)->load());
    if (s != playing || v != version || i != pattern) { playing = s; version = v; pattern = i; repaint(); }
}

void StepGrid::paint (Graphics& g)
{
    const auto levels = shown();
    const float w = static_cast<float> (getWidth()) / pllglitch::chopSteps, h = static_cast<float> (getHeight());
    for (int i = 0; i < pllglitch::chopSteps; ++i)
    {
        const auto cell = Rectangle<float> (w * static_cast<float> (i), 0, w, h).reduced (2.0f, 0);
        g.setColour (i % 4 == 0 ? colours::line : colours::well);
        g.fillRoundedRectangle (cell, 3.0f);
        g.setColour (colours::well);
        g.fillRoundedRectangle (cell.reduced (1.0f), 3.0f);
        const float v = levels[static_cast<size_t> (i)];
        g.setColour (i == playing ? colours::locked : colours::text.withAlpha (0.85f));
        if (v > 0.0f) g.fillRoundedRectangle (cell.reduced (1.0f).withTop (h - 1.0f - (h - 2.0f) * v), 3.0f);
        else if (i == playing) g.fillRect (cell.reduced (1.0f).removeFromBottom (2.0f));
    }
}

void StepGrid::set (Point<float> p)
{
    // Join up fast drags so no step is skipped.
    const int a = stepAt (last.x), b = stepAt (p.x);
    const float v = erasing ? 0.0f : jlimit (0.0f, 1.0f, 1.0f - p.y / static_cast<float> (getHeight()));
    for (int i = jmin (a, b); i <= jmax (a, b); ++i) processor.curves.setStep (i, v > 0.93f ? 1.0f : v < 0.06f ? 0.0f : v);
    last = p;
    repaint();
}

void StepGrid::mouseDown (const MouseEvent& e)
{
    processor.history.remember();
    const auto levels = shown();
    for (int i = 0; i < pllglitch::chopSteps; ++i) processor.curves.setStep (i, levels[static_cast<size_t> (i)]);
    auto* p = processor.state.getParameter (ids::chopPattern);
    p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (pllglitch::numChopPatterns)));

    last = e.position;
    const int s = stepAt (e.position.x);
    erasing = levels[static_cast<size_t> (s)] > 0.0f;
    processor.curves.setStep (s, erasing ? 0.0f : 1.0f);
    repaint();
}

void StepGrid::mouseDrag (const MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 4) return;
    if (std::abs (e.getDistanceFromDragStartY()) > 4) erasing = false;      // a vertical move sets a level
    set (e.position);
}

//==============================================================================
RhythmPage::RhythmPage (PllGlitchProcessor& p)
    : processor (p),
      chopOn (p, ids::chopOn, "Chop", "Rhythmic gate after the circuit."),
      chopSync (p, ids::chopSync, "Sync", "On: steps are note values locked to the song position. Off: free rate."),
      plateOn (p, ids::plateOn, "Plate", "Plate reverb. Its tail is added after the chop, so it rings through the gaps."),
      pattern (p, ids::chopPattern, "16-step pattern."),
      grid (p),
      rate (p, ids::chopRate, "Rate", "Steps per second.", false),
      division (p, ids::chopDivision, "Step", "Length of one step.", false),
      depth (p, ids::chopDepth, "Depth", "How far the gaps drop. 100 is silence.", false),
      gate (p, ids::chopGate, "Gate", "How much of each step sounds. At 100, steps run together.", false),
      shape (p, ids::chopShape, "Shape", "Left: steps die away like a pluck. Centre: square. Right: steps swell.", false),
      swing (p, ids::chopSwing, "Swing", "Delays every second step.", false),
      smooth (p, ids::chopSmooth, "Smooth", "Softens the edges, from half a millisecond to 40.", false),
      decay (p, ids::plateDecay, "Decay", "Seconds for the tail to fall by 60 dB.", false),
      preDelay (p, ids::platePreDelay, "Pre-Delay", "Gap before the reverb starts.", false),
      damping (p, ids::plateDamping, "Damping", "How much faster the highs die.", false),
      diffusion (p, ids::plateDiffusion, "Diffusion", "Low: separate echoes. High: a dense wash.", false),
      modulation (p, ids::plateModulation, "Modulation", "Slow movement in the plate. Breaks up ringing notes.", false),
      width (p, ids::plateWidth, "Width", "Stereo width of the reverb.", false),
      plateSend (p, ids::plateSend, "Plate Send", "Feeds the plate with the signal from before the chop.", false),
      chopSend (p, ids::chopSend, "Chop Send", "Feeds the plate with the chopped signal only. Each chop leaves a tail. Silent while Chop is off.", false),
      level (p, ids::plateLevel, "Level", "Level of the reverb in the output.", false)
{
    setInterceptsMouseClicks (false, true);
    for (auto* c : std::initializer_list<Component*> { &chopOn, &chopSync, &plateOn, &pattern, &grid, &rate, &division, &depth, &gate, &shape, &swing, &smooth,
            &decay, &preDelay, &damping, &diffusion, &modulation, &width, &plateSend, &chopSend, &level })
        addAndMakeVisible (*c);
    refresh();
}

void RhythmPage::refresh()
{
    const bool sync = chopSync.getToggleState(), chop = chopOn.getToggleState(), plate = plateOn.getToggleState();
    division.setVisible (sync);
    rate.setVisible (! sync);
    chopSend.setEnabled (plate && chop);
    for (auto* c : std::initializer_list<Component*> { &decay, &preDelay, &damping, &diffusion, &modulation, &width, &plateSend, &level }) c->setEnabled (plate);
    for (auto* c : std::initializer_list<Component*> { &rate, &division, &depth, &gate, &shape, &swing, &smooth }) c->setEnabled (chop);
    grid.refresh();
    if (! isShowing()) return;
    for (auto* k : { &rate, &division, &depth, &gate, &shape, &swing, &smooth, &decay, &preDelay, &damping, &diffusion, &modulation, &width, &plateSend, &chopSend, &level })
        k->refreshMidi();
}

void RhythmPage::paint (Graphics& g)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (72.0f, 72.0f, 816.0f, 244.0f, 6.0f);
    g.fillRoundedRectangle (72.0f, 328.0f, 816.0f, 230.0f, 6.0f);
    g.setColour (colours::line);
    g.fillRect (596.0f, 390.0f, 1.0f, 140.0f);
}

void RhythmPage::resized()
{
    chopOn.setBounds (88, 84, 110, 28);
    pattern.setBounds (210, 84, 200, 28);
    chopSync.setBounds (780, 84, 100, 28);
    grid.setBounds (88, 124, 784, 62);
    int x = 104;
    for (auto* k : { &division, &depth, &gate, &shape, &swing, &smooth }) { k->setBounds (x, 196, 96, 112); x += 130; }
    rate.setBounds (division.getBounds());

    plateOn.setBounds (88, 340, 110, 28);
    x = 84;
    for (auto* k : { &decay, &preDelay, &damping, &diffusion, &modulation, &width }) { k->setBounds (x, 400, 80, 120); x += 84; }
    x = 604;
    for (auto* k : { &plateSend, &chopSend, &level }) { k->setBounds (x, 392, 90, 134); x += 92; }
}
