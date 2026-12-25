#pragma once
#include "Controls.h"

// The drawing canvas. Works with a mouse, a trackpad or a stylus: a pen arrives as pointer events like the others.
// Every change is audible at once and goes into the undo history as one step per stroke.
class CurveEditor : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class Tool { draw, bezier, points };

    explicit CurveEditor (PllGlitchProcessor&);

    void setCurveIndex (int);
    int  curveIndex() const { return index; }
    void setTool (Tool);
    Tool tool() const { return current; }
    void setSnap (bool shouldSnap) { snap = shouldSnap; repaint(); }
    void setColumns (int c) { columns = c; repaint(); }
    void zoomBy (float factor);         // about the middle
    void showAll();
    void refresh();                     // 30 Hz

    // Replaces the whole curve, as one undo step.
    void replace (const pllglitch::Curve&);

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = {}; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMagnify (const juce::MouseEvent&, float) override;
    bool keyPressed (const juce::KeyPress&) override;

    juce::Point<float> toScreen (double x, double y) const;
    juce::Point<double> toCurve (juce::Point<float>) const;

private:
    struct Mark { double y; juce::String text; };
    enum class Part { nothing, node, handleIn, handleOut };
    struct Grab { Part what = Part::nothing; int node = -1; };

    pllglitch::Destination destination (int curve) const;
    bool chopSynced() const;
    std::vector<Mark> marks() const;
    double snapY (double) const;
    double snapX (double) const;
    juce::String describe (double y) const;
    juce::Rectangle<float> plot() const;
    Grab grabAt (juce::Point<float>) const;
    void zoomAbout (double x, float factor);
    void commit (const pllglitch::Curve&);
    void strokeTo (juce::Point<double>);
    void nodeMenu (int node);

    PllGlitchProcessor& processor;
    int index = 0, columns = 16, selected = -1;
    Tool current = Tool::draw;
    bool snap = false;
    double from = 0.0, to = 1.0;        // visible part

    pllglitch::Curve curve, before;     // before: as it was when the gesture began
    std::vector<pllglitch::Curve::Sample> stroke;
    Grab grab;
    bool busy = false;
    std::optional<juce::Point<float>> hover;
    int version = -1;
    float playheads[pllglitch::numCurves] {};
    juce::String shownSettings;
};
