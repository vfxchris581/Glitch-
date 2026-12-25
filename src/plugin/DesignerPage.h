#pragma once
#include "CurveEditor.h"

class DesignerPage : public juce::Component
{
public:
    explicit DesignerPage (PllGlitchProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();             // 30 Hz

    CurveEditor& canvas() { return editor; }

private:
    // One set of controls per curve; only the chosen curve's set is visible.
    struct Strip : juce::Component
    {
        Strip (PllGlitchProcessor&, int index);
        void resized() override;
        void paint (juce::Graphics&) override;
        void refresh();
        Switch on, sync, loop;
        Choice destination, direction;
        Knob amount, length, seconds;
    };

    void choose (int index);
    void shapeMenu();
    void saveShape();
    void importShape();
    void exportShape();
    void say (const juce::String& title, const juce::String& text);

    PllGlitchProcessor& processor;
    ShapeLibrary library;
    CurveEditor editor;
    juce::TextButton chooser[pllglitch::numCurves], drawTool { "Draw" }, bezierTool { "Bezier" }, pointsTool { "Points" },
        zoomOut { "-" }, zoomIn { "+" }, fit { "Fit" }, shapes { "Shapes..." };
    juce::ToggleButton snap { "Snap" };
    juce::ComboBox grid;
    std::unique_ptr<Strip> strips[pllglitch::numCurves];
    int chosen = 0;
    std::unique_ptr<juce::AlertWindow> dialog;
    std::unique_ptr<juce::FileChooser> chooserDialog;
};
