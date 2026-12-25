#include "Controls.h"

using namespace juce;

Knob::Knob (PllGlitchProcessor& p, const String& id, const String& t, const String& tip, bool big)
    : processor (p), parameter (*p.state.getParameter (id)), title (t), attachment (p.state, id, slider), large (big)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::TextBoxBelow, false, large ? 90 : 62, large ? 22 : 18);
    slider.setTextValueSuffix (parameter.getLabel().isEmpty() ? String() : " " + parameter.getLabel());
    slider.setDoubleClickReturnValue (true, parameter.convertFrom0to1 (parameter.getDefaultValue()));
    slider.setTooltip (tip + "\nDouble-click resets. Right-click for MIDI learn.");
    slider.setTitle (parameter.getName (64));
    slider.setWantsKeyboardFocus (true);
    slider.onMenu = [this] { showMenu(); };
    addAndMakeVisible (slider);
    refreshMidi();
}

void Knob::showDetents (const String& labels)
{
    slider.getProperties().set ("positions", labels);
    slider.repaint();
}

void Knob::resized()
{
    slider.setBounds (getLocalBounds().withTrimmedTop (large ? 26 : 20));
}

void Knob::paint (Graphics& g)
{
    g.setColour (colours::text.withMultipliedAlpha (isEnabled() ? 1.0f : 0.4f));
    g.setFont (large ? FontOptions (18.0f, Font::bold) : FontOptions (13.0f));
    auto top = getLocalBounds().removeFromTop (large ? 24 : 18);
    if (badge.isNotEmpty())
    {
        g.setColour (colours::locked);
        g.setFont (FontOptions (large ? 14.0f : 12.0f));
        g.drawText (badge, top, Justification::centred);
        return;
    }
    g.drawText (title, top, Justification::centred);
}

void Knob::refreshMidi()
{
    const int index = parameter.getParameterIndex(), cc = processor.midi.ccFor (index);
    const String now = processor.midi.learningParameter() == index ? String ("move a control")
                     : cc >= 0 ? title + "  CC" + String (cc) : String();
    if (now != badge) { badge = now; repaint(); }
}

void Knob::showMenu()
{
    const int index = parameter.getParameterIndex(), cc = processor.midi.ccFor (index);
    const bool learning = processor.midi.learningParameter() == index;
    PopupMenu m;
    m.addSectionHeader (parameter.getName (64));
    m.addItem (learning ? "Cancel MIDI learn" : "MIDI learn", [this, index, learning] { processor.midi.learn (learning ? -1 : index); });
    m.addItem ("Forget CC " + String (cc), cc >= 0, false, [this, index] { processor.midi.clear (index); });
    m.addSeparator();
    m.addItem ("Reset to default", [this] { slider.setValue (parameter.convertFrom0to1 (parameter.getDefaultValue()), sendNotificationSync); });
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (slider));
}
