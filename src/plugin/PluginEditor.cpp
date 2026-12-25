#include "PluginEditor.h"

using namespace juce;

//==============================================================================
Knob::Knob (PllGlitchProcessor& p, const char* id, const String& t, const String& tip, bool big)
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

//==============================================================================
PllGlitchEditor::PllGlitchEditor (PllGlitchProcessor& p)
    : AudioProcessorEditor (p), processor (p),
      glitch     (p, ids::glitch, "Glitch", "Depth of the error. Feeds the phase comparator's error into the oscillator and removes the loop's damping.", true),
      confusion  (p, ids::confusion, "Confusion", "How hard it is to track the guitar. Strips the conditioning in front of the comparator, so harmonics start to trigger it. Bright pickups confuse it sooner.", true),
      lockUp     (p, ids::lockUp, "Lock-Up", "How long an error lasts. When the loop loses the note it hangs on the wrong one, then recovers.", true),
      frequency  (p, ids::frequency, "Frequency", "1 to 6: octaves above the note. A to D: the same circuit with a carrier mixed in, which makes the pitch wander.", true),
      carrier    (p, ids::carrier, "Carrier", "Carrier frequency for modes A to D.", false),
      routeAttachment (*p.state.getParameter (ids::route), [this] (float v) { routeMix.setToggleState (v < 0.5f, dontSendNotification); routeVca.setToggleState (v >= 0.5f, dontSendNotification); }),
      carrierSourceAttachment (*p.state.getParameter (ids::carrierSource), [this] (float v) { carrierInternal.setToggleState (v < 0.5f, dontSendNotification); carrierSidechain.setToggleState (v >= 0.5f, dontSendNotification); }),
      frequencyWatch (*p.state.getParameter (ids::frequency), [this] (float v)
      {
          const bool on = v >= 5.5f;
          carrier.setEnabled (on);
          carrierInternal.setEnabled (on);
          carrierSidechain.setEnabled (on);
      }),
      originalAttachment (p.state, ids::originalMode, original),
      autoLevelAttachment (p.state, ids::autoLevel, autoLevel),
      bypassAttachment (p.state, ids::bypass, bypass),
      inputGain  (p, ids::inputGain, "Input", "Match your interface: hard picking should reach about -6 dB on the IN meter. Works in Original Mode.", false),
      outputGain (p, ids::outputGain, "Output", "Output level. Works in Original Mode.", false),
      mix        (p, ids::mix, "Mix", "Left: guitar only. Centre: both at full level, like the pedal. Right: circuit only.", false),
      sensitivity (p, ids::sensitivity, "Sensitivity", "Gain in front of the circuit. Higher catches quieter playing and clips sooner.", false),
      tracking   (p, ids::tracking, "Tracking", "Loop speed. Higher snaps to notes faster but is less steady on low strings.", false),
      instability (p, ids::instability, "Instability", "Supply sag, drift and leakage in the circuit.", false),
      noise      (p, ids::noise, "Noise", "Hiss and oscillator bleed, and noise at the comparator.", false),
      dynamics   (p, ids::dynamics, "Dynamics", "0: pulses at fixed level, like the circuit. 100: pulses follow your picking.", false),
      shape      (p, ids::shape, "Shape", "Left: darker, rounded pulses. Right: brighter edges.", false),
      width      (p, ids::width, "Width", "Adds a second circuit with different component values on the right side.", false)
{
    setLookAndFeel (&look);
    addAndMakeVisible (content);

    for (auto* c : std::initializer_list<Component*> { &previous, &presetBox, &next, &save, &remove, &undo, &redo, &bypass, &inputMeter, &outputMeter,
            &trace, &status, &glitch, &confusion, &lockUp, &frequency, &carrier, &routeMix, &routeVca, &carrierInternal, &carrierSidechain,
            &original, &autoLevel, &inputGain, &outputGain, &mix, &sensitivity, &tracking, &instability, &noise, &dynamics, &shape, &width })
        content.addAndMakeVisible (*c);

    frequency.showDetents ("1 2 3 4 5 6 A B C D");
    content.sendLookAndFeelChange();

    previous.setTitle ("Previous preset");
    next.setTitle ("Next preset");
    presetBox.setTitle ("Preset");
    previous.onClick = [this] { processor.history.remember(); processor.presets.step (-1); };
    next.onClick = [this] { processor.history.remember(); processor.presets.step (1); };
    presetBox.onChange = [this] { presetChosen(); };
    save.onClick = [this] { savePreset(); };
    save.setTooltip ("Save the current settings as your own preset.");
    remove.setTooltip ("Move this user preset to the bin.");
    remove.onClick = [this] { processor.presets.deleteUser (processor.presets.currentName()); shownPreset.clear(); };
    undo.onClick = [this] { processor.history.undo(); };
    redo.onClick = [this] { processor.history.redo(); };

    auto pair = [] (TextButton& a, TextButton& b, ParameterAttachment& att)
    {
        a.setConnectedEdges (Button::ConnectedOnRight);
        b.setConnectedEdges (Button::ConnectedOnLeft);
        a.onClick = [&att] { att.setValueAsCompleteGesture (0.0f); };
        b.onClick = [&att] { att.setValueAsCompleteGesture (1.0f); };
    };
    pair (routeMix, routeVca, routeAttachment);
    pair (carrierInternal, carrierSidechain, carrierSourceAttachment);
    routeMix.setTooltip ("The circuit's pulses are mixed with the guitar.");
    routeVca.setTooltip ("The pulses chop the guitar itself through a VCA.");
    carrierInternal.setTooltip ("The carrier runs at the Carrier knob's frequency.");
    carrierSidechain.setTooltip ("Each rising edge on the plugin's Clock sidechain flips the carrier, like the pedal's clock input.");
    original.setTooltip ("On: only the pedal's own controls and the two level knobs are active. Off: the advanced controls join in.");
    autoLevel.setTooltip ("Keeps the circuit's level matched to the guitar.");
    inputMeter.setTooltip ("Level into the circuit. Click to clear the clip light.");
    outputMeter.setTooltip ("Output level. Click to clear the clip light.");
    trace.setTooltip ("The pitch the loop is following. Green: locked. Amber: slipping. Red: locked up.");

    status.setJustificationType (Justification::centredLeft);
    status.setFont (FontOptions (14.0f));

    routeAttachment.sendInitialUpdate();
    carrierSourceAttachment.sendInitialUpdate();
    frequencyWatch.sendInitialUpdate();
    original.onStateChange = [this] { updateAdvanced(); };
    updateAdvanced();
    refreshPresetMenu();
    layoutContent();

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio (static_cast<double> (baseWidth) / baseHeight);
    setResizeLimits (baseWidth * 7 / 10, baseHeight * 7 / 10, baseWidth * 2, baseHeight * 2);
    const int w = processor.editorWidth.load();
    const int start = w > 0 ? jlimit (baseWidth * 7 / 10, baseWidth * 2, w) : baseWidth;
    setSize (start, start * baseHeight / baseWidth);
    startTimerHz (30);
}

PllGlitchEditor::~PllGlitchEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void PllGlitchEditor::updateAdvanced()
{
    const bool on = ! original.getToggleState();
    for (auto* c : std::initializer_list<Component*> { &mix, &sensitivity, &tracking, &instability, &noise, &dynamics, &shape, &width, &autoLevel })
        c->setEnabled (on);
}

void PllGlitchEditor::refreshPresetMenu()
{
    const auto f = processor.presets.factoryNames(), u = processor.presets.userNames();
    presetBox.clear (dontSendNotification);
    presetBox.addSectionHeading ("Factory");
    presetBox.addItemList (f, 1);
    if (! u.isEmpty())
    {
        presetBox.addSectionHeading ("Yours");
        presetBox.addItemList (u, 1001);
    }
    shownPreset = processor.presets.currentName();
    const int user = u.indexOf (shownPreset);
    remove.setEnabled (user >= 0);
    const int id = user >= 0 ? 1001 + user : f.indexOf (shownPreset) + 1;
    if (id > 0) presetBox.setSelectedId (id, dontSendNotification);
    else presetBox.setText (shownPreset, dontSendNotification);
}

void PllGlitchEditor::presetChosen()
{
    const int id = presetBox.getSelectedId();
    if (id <= 0) return;
    processor.history.remember();
    if (id > 1000 ? processor.presets.loadUser (presetBox.getText()) : processor.presets.loadFactory (id - 1)) return;
    processor.history.undo();
    AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Preset not loaded", "\"" + presetBox.getText() + "\" could not be read.", {}, this);
    shownPreset.clear();
}

void PllGlitchEditor::savePreset()
{
    dialog = std::make_unique<AlertWindow> ("Save preset", "Name:", MessageBoxIconType::NoIcon, this);
    dialog->setLookAndFeel (&look);
    dialog->addTextEditor ("name", processor.presets.factoryNames().contains (processor.presets.currentName()) ? String() : processor.presets.currentName());
    dialog->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    dialog->enterModalState (true, ModalCallbackFunction::create ([safe = SafePointer<PllGlitchEditor> (this)] (int result)
    {
        if (safe == nullptr || safe->dialog == nullptr) return;
        const auto name = safe->dialog->getTextEditorContents ("name").trim();
        safe->dialog->setVisible (false);
        safe->dialog.reset();
        if (result != 1 || name.isEmpty()) return;

        // A user preset with a factory name could never be told apart in the menu.
        const bool taken = safe->processor.presets.factoryNames().contains (name, true);
        if (taken || ! safe->processor.presets.saveUser (name))
            AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Preset not saved",
                taken ? "\"" + name + "\" is a factory preset. Choose another name."
                      : "Could not write to " + safe->processor.presets.folder().getFullPathName(), {}, safe.getComponent());
        safe->shownPreset.clear();
    }));
}

void PllGlitchEditor::timerCallback()
{
    auto& d = processor.display;
    inputMeter.push (d.inputPeak.exchange (0.0f));
    outputMeter.push (d.outputPeak.exchange (0.0f));

    const float hz = d.trackedHz.load();
    loopState = ! d.gateOpen.load() ? LoopTrace::State::idle : d.held.load() ? LoopTrace::State::held
              : d.error.load() > 0.2f ? LoopTrace::State::slipping : LoopTrace::State::locked;
    trace.push (hz, loopState);

    String text ("Waiting for guitar");
    if (loopState != LoopTrace::State::idle)
    {
        const int note = jlimit (0, 127, roundToInt (69.0f + 12.0f * std::log2 (jmax (hz, 8.2f) / 440.0f)));
        text = String (loopState == LoopTrace::State::held ? "Locked up" : loopState == LoopTrace::State::slipping ? "Slipping" : "Locked")
             + "  " + MidiMessage::getMidiNoteName (note, true, true, 4) + "  " + String (roundToInt (hz)) + " Hz in, "
             + String (roundToInt (d.outputHz.load())) + " Hz out";
    }
    status.setText (text, dontSendNotification);
    status.setColour (Label::textColourId, loopState == LoopTrace::State::idle ? colours::dim : LoopTrace::colourFor (loopState));

    undo.setEnabled (processor.history.canUndo());
    redo.setEnabled (processor.history.canRedo());
    if (shownPreset != processor.presets.currentName() || shownPreset.isEmpty()) refreshPresetMenu();
    for (auto* k : { &glitch, &confusion, &lockUp, &frequency, &carrier, &inputGain, &outputGain, &mix, &sensitivity, &tracking,
                     &instability, &noise, &dynamics, &shape, &width })
        k->refreshMidi();
}

void PllGlitchEditor::layoutContent()
{
    content.setSize (baseWidth, baseHeight);

    previous.setBounds (236, 14, 28, 28);
    presetBox.setBounds (268, 14, 246, 28);
    next.setBounds (518, 14, 28, 28);
    save.setBounds (556, 14, 58, 28);
    remove.setBounds (620, 14, 62, 28);
    undo.setBounds (700, 14, 58, 28);
    redo.setBounds (764, 14, 58, 28);
    bypass.setBounds (848, 14, 100, 28);

    inputMeter.setBounds (20, 72, 32, 336);
    outputMeter.setBounds (baseWidth - 52, 72, 32, 336);
    trace.setBounds (72, 72, 816, 92);
    status.setBounds (68, 166, 600, 24);

    const int top = 200, kw = 158, kh = 206;
    glitch.setBounds (72, top, kw, kh);
    confusion.setBounds (72 + 168, top, kw, kh);
    lockUp.setBounds (72 + 336, top, kw, kh);
    frequency.setBounds (72 + 504, top, kw, kh);

    const int cx = 762;
    routeMix.setBounds (cx, top + 26, 63, 28);
    routeVca.setBounds (cx + 63, top + 26, 63, 28);
    carrier.setBounds (cx + 18, top + 66, 90, 100);
    carrierInternal.setBounds (cx, top + 174, 58, 26);
    carrierSidechain.setBounds (cx + 58, top + 174, 68, 26);

    original.setBounds (24, 436, 150, 28);
    autoLevel.setBounds (24, 472, 150, 28);
    int x = 176;
    for (auto* k : { &inputGain, &outputGain, &mix, &sensitivity, &tracking, &instability, &noise, &dynamics, &shape, &width })
    {
        k->setBounds (x, 436, 74, 112);
        x += 77;
    }
}

void PllGlitchEditor::resized()
{
    content.setTransform (AffineTransform::scale (static_cast<float> (getWidth()) / baseWidth));
    processor.editorWidth = getWidth();
}

void PllGlitchEditor::paint (Graphics& g) { g.fillAll (colours::chassis); }

void PllGlitchEditor::paintContent (Graphics& g)
{
    g.setColour (colours::panel);
    g.fillRect (0, 0, baseWidth, 56);
    g.fillRoundedRectangle (12.0f, 424.0f, baseWidth - 24.0f, 134.0f, 6.0f);

    g.setColour (colours::text);
    g.setFont (FontOptions (24.0f, Font::bold));
    g.drawText ("PLL Glitch", 24, 12, 200, 32, Justification::centredLeft);

    g.setFont (FontOptions (14.0f));
    g.drawText ("Route", 762, 200, 126, 22, Justification::centred);

    g.setColour (colours::dim);
    g.setFont (FontOptions (12.0f));
    g.drawText (original.getToggleState() ? "Original Mode: the pedal's controls and levels only. Switch it off to use the advanced controls."
                                          : "Advanced controls on.",
                24, 564, 700, 20, Justification::centredLeft);
    g.drawText ("v" JucePlugin_VersionString, baseWidth - 124, 564, 100, 20, Justification::centredRight);
}
