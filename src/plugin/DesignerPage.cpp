#include "DesignerPage.h"

using namespace juce;

DesignerPage::Strip::Strip (PllGlitchProcessor& p, int i)
    : on (p, ids::curve (i, ids::on), "On", "Connects this curve to its destination."),
      sync (p, ids::curve (i, ids::sync), "Sync", "On: length in bars, locked to the song position. A bar is four beats. Off: length in seconds."),
      loop (p, ids::curve (i, ids::loop), "Loop", "On: repeats. Off: plays once each time you pick a note, then holds its last value."),
      destination (p, ids::curve (i, ids::destination), "What the curve controls."),
      direction (p, ids::curve (i, ids::direction), "Which way it plays."),
      amount (p, ids::curve (i, ids::amount), "Amount", "How far the drawing takes over. 0: the knob or your guitar decides. 100: the drawing does.", false),
      length (p, ids::curve (i, ids::length), "Length", "One pass through the drawing.", false),
      seconds (p, ids::curve (i, ids::seconds), "Length", "One pass through the drawing.", false)
{
    for (auto* c : std::initializer_list<Component*> { &on, &sync, &loop, &destination, &direction, &amount, &length, &seconds }) addAndMakeVisible (*c);
    refresh();
}

void DesignerPage::Strip::refresh()
{
    length.setVisible (sync.getToggleState());
    seconds.setVisible (! sync.getToggleState());
    if (isShowing()) for (auto* k : { &amount, &length, &seconds }) k->refreshMidi();
}

void DesignerPage::Strip::paint (Graphics& g)
{
    g.setColour (colours::text);
    g.setFont (FontOptions (13.0f));
    g.drawText ("Destination", 100, 6, 170, 18, Justification::centredLeft);
    g.drawText ("Direction", 560, 6, 130, 18, Justification::centredLeft);
}

void DesignerPage::Strip::resized()
{
    on.setBounds (12, 28, 80, 28);
    destination.setBounds (100, 28, 170, 28);
    amount.setBounds (300, 4, 90, 100);
    length.setBounds (420, 4, 90, 100);
    seconds.setBounds (length.getBounds());
    direction.setBounds (560, 28, 130, 28);
    sync.setBounds (716, 16, 92, 28);
    loop.setBounds (716, 52, 92, 28);
}

//==============================================================================
DesignerPage::DesignerPage (PllGlitchProcessor& p) : processor (p), editor (p)
{
    setInterceptsMouseClicks (false, true);
    for (int i = 0; i < pllglitch::numCurves; ++i)
    {
        auto& b = chooser[i];
        b.setButtonText (String::charToString (static_cast<juce_wchar> ('A' + i)));
        b.setTitle ("Edit curve " + b.getButtonText());
        b.setTooltip ("Edit curve " + b.getButtonText() + ". Four curves can run at once.");
        b.setColour (TextButton::textColourOffId, colours::curve (i));
        b.onClick = [this, i] { choose (i); };
        addAndMakeVisible (b);
        strips[i] = std::make_unique<Strip> (p, i);
        addChildComponent (*strips[i]);
    }

    drawTool.setTooltip ("Draw freehand with the mouse, trackpad or a pen. Drawing over a line replaces it.");
    bezierTool.setTooltip ("Click to set a point, and drag before letting go to bend the line. Alt bends one side only.");
    pointsTool.setTooltip ("Move points and handles. Double-click: add a point, or switch one between smooth and corner. Delete removes.");
    auto pick = [this] (CurveEditor::Tool t) { editor.setTool (t); refresh(); };
    drawTool.onClick = [pick] { pick (CurveEditor::Tool::draw); };
    bezierTool.onClick = [pick] { pick (CurveEditor::Tool::bezier); };
    pointsTool.onClick = [pick] { pick (CurveEditor::Tool::points); };
    drawTool.setConnectedEdges (Button::ConnectedOnRight);
    bezierTool.setConnectedEdges (Button::ConnectedOnLeft | Button::ConnectedOnRight);
    pointsTool.setConnectedEdges (Button::ConnectedOnLeft);

    snap.setTooltip ("Snaps to the grid and to whole steps: semitones, harmonics, note values or 5 %. Freehand strokes become staircases.");
    snap.onClick = [this] { editor.setSnap (snap.getToggleState()); };
    const int columns[] { 4, 8, 12, 16, 24, 32, 64 };
    for (int c : columns) grid.addItem (String (c) + " columns", c);
    grid.setSelectedId (16, dontSendNotification);
    grid.setTitle ("Grid columns");
    grid.onChange = [this] { editor.setColumns (grid.getSelectedId()); };

    zoomIn.setTitle ("Zoom in");
    zoomOut.setTitle ("Zoom out");
    fit.setTooltip ("Show the whole curve. Pinch, or Ctrl/Cmd and scroll, zooms at the pointer; scrolling moves along.");
    zoomIn.onClick = [this] { editor.zoomBy (1.6f); };
    zoomOut.onClick = [this] { editor.zoomBy (1.0f / 1.6f); };
    fit.onClick = [this] { editor.showAll(); };
    shapes.setTooltip ("Ready-made shapes, your own shapes, import and export.");
    shapes.onClick = [this] { shapeMenu(); };

    for (auto* c : std::initializer_list<Component*> { &editor, &drawTool, &bezierTool, &pointsTool, &snap, &grid, &zoomOut, &zoomIn, &fit, &shapes }) addAndMakeVisible (*c);
    choose (0);
}

void DesignerPage::choose (int i)
{
    chosen = i;
    editor.setCurveIndex (i);
    for (int k = 0; k < pllglitch::numCurves; ++k)
    {
        strips[k]->setVisible (k == i);
        chooser[k].setToggleState (k == i, dontSendNotification);
    }
}

void DesignerPage::refresh()
{
    const auto t = editor.tool();
    drawTool.setToggleState (t == CurveEditor::Tool::draw, dontSendNotification);
    bezierTool.setToggleState (t == CurveEditor::Tool::bezier, dontSendNotification);
    pointsTool.setToggleState (t == CurveEditor::Tool::points, dontSendNotification);
    strips[chosen]->refresh();
    editor.refresh();
}

void DesignerPage::paint (Graphics& g)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (72.0f, 442.0f, 816.0f, 114.0f, 6.0f);
}

void DesignerPage::resized()
{
    int x = 72;
    for (auto& b : chooser) { b.setBounds (x, 68, 34, 26); x += 38; }
    drawTool.setBounds (238, 68, 58, 26);
    bezierTool.setBounds (296, 68, 58, 26);
    pointsTool.setBounds (354, 68, 58, 26);
    snap.setBounds (426, 68, 84, 26);
    grid.setBounds (512, 68, 116, 26);
    zoomOut.setBounds (644, 68, 28, 26);
    zoomIn.setBounds (676, 68, 28, 26);
    fit.setBounds (708, 68, 40, 26);
    shapes.setBounds (798, 68, 90, 26);
    editor.setBounds (72, 100, 816, 334);
    for (auto& s : strips) s->setBounds (72, 446, 816, 108);
}

//==============================================================================
void DesignerPage::shapeMenu()
{
    using pllglitch::Curve;
    PopupMenu factory, mine, del, m;
    const auto names = Curve::shapeNames();
    for (size_t i = 0; i < names.size(); ++i) factory.addItem (names[i], [this, i] { editor.replace (Curve::shape (static_cast<int> (i))); });
    const auto own = library.names();
    for (auto& n : own)
    {
        mine.addItem (n, [this, n] { if (auto c = library.load (n)) editor.replace (*c); else say ("Shape not loaded", "\"" + n + "\" could not be read."); });
        del.addItem (n, [this, n] { library.remove (n); });
    }
    m.addSubMenu ("Ready-made", factory);
    m.addSubMenu ("Yours", mine, ! own.isEmpty());
    m.addSeparator();
    m.addItem ("Save to yours...", [this] { saveShape(); });
    m.addSubMenu ("Move to bin", del, ! own.isEmpty());
    m.addItem ("Import file...", [this] { importShape(); });
    m.addItem ("Export file...", [this] { exportShape(); });
    m.addSeparator();
    auto edit = [this] (void (Curve::*action)()) { auto c = processor.curves.curve (chosen); (c.*action)(); editor.replace (c); };
    m.addItem ("Mirror left to right", [edit] { edit (&Curve::reverse); });
    m.addItem ("Turn upside down", [edit] { edit (&Curve::invert); });
    m.addItem ("Smooth", [edit] { edit (&Curve::smoothOut); });
    PopupMenu copy;
    for (int i = 0; i < pllglitch::numCurves; ++i)
        if (i != chosen) copy.addItem ("Curve " + String::charToString (static_cast<juce_wchar> ('A' + i)), [this, i] { processor.history.remember(); processor.curves.setCurve (i, processor.curves.curve (chosen)); });
    m.addSubMenu ("Copy to", copy);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (shapes));
}

void DesignerPage::say (const String& title, const String& text)
{
    AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, title, text, {}, this);
}

void DesignerPage::saveShape()
{
    dialog = std::make_unique<AlertWindow> ("Save shape", "Name:", MessageBoxIconType::NoIcon, this);
    dialog->setLookAndFeel (&getLookAndFeel());
    dialog->addTextEditor ("name", {});
    dialog->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    dialog->enterModalState (true, ModalCallbackFunction::create ([safe = SafePointer<DesignerPage> (this)] (int result)
    {
        if (safe == nullptr || safe->dialog == nullptr) return;
        const auto name = safe->dialog->getTextEditorContents ("name").trim();
        safe->dialog->setVisible (false);
        safe->dialog.reset();
        if (result == 1 && name.isNotEmpty() && ! safe->library.save (name, safe->processor.curves.curve (safe->chosen)))
            safe->say ("Shape not saved", "Could not write to " + safe->library.getFolder().getFullPathName());
    }));
}

void DesignerPage::importShape()
{
    chooserDialog = std::make_unique<FileChooser> ("Import a shape", File::getSpecialLocation (File::userDocumentsDirectory), String ("*") + ShapeLibrary::fileExtension);
    chooserDialog->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [safe = SafePointer<DesignerPage> (this)] (const FileChooser& f)
    {
        if (safe == nullptr || f.getResult() == File()) return;
        if (auto c = ShapeLibrary::importFrom (f.getResult())) safe->editor.replace (*c);
        else safe->say ("Shape not imported", f.getResult().getFileName() + " is not a PLL Glitch shape.");
    });
}

void DesignerPage::exportShape()
{
    chooserDialog = std::make_unique<FileChooser> ("Export this shape", File::getSpecialLocation (File::userDocumentsDirectory).getChildFile (String ("Shape") + ShapeLibrary::fileExtension), String ("*") + ShapeLibrary::fileExtension);
    chooserDialog->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [safe = SafePointer<DesignerPage> (this)] (const FileChooser& f)
    {
        if (safe == nullptr || f.getResult() == File()) return;
        const auto file = f.getResult().withFileExtension (ShapeLibrary::fileExtension);
        if (! ShapeLibrary::exportTo (file, safe->processor.curves.curve (safe->chosen))) safe->say ("Shape not exported", "Could not write " + file.getFullPathName());
    });
}
