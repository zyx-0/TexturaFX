#include "PluginEditor.h"

using P = TexturaProcessor;

static const char* rowNames[P::numRows] = { "FILTER", "STUTTER", "PULSAR", "TAPE", "CHORUS", "RESONATOR", "DELAY", "NEBULA" };

//==============================================================================
//  PatternGrid
//==============================================================================
bool PatternGrid::cellAt (juce::Point<float> p, int& row, int& col, bool clampToBounds) const
{
    const float cw = ((float) getWidth() - labelW) / (float) P::numSteps;
    const float rh = ((float) getHeight() - headerH) / (float) P::numRows;
    const int c = (int) std::floor ((p.x - labelW) / cw);
    const int r = (int) std::floor ((p.y - headerH) / rh);

    if (! clampToBounds && (c < 0 || c >= P::numSteps || r < 0 || r >= P::numRows))
        return false;

    col = juce::jlimit (0, P::numSteps - 1, c);
    row = juce::jlimit (0, P::numRows - 1, r);
    return true;
}

void PatternGrid::mouseDown (const juce::MouseEvent& e)
{
    const float rh = ((float) getHeight() - headerH) / (float) P::numRows;
    if (e.position.x < labelW)                                   // clic en la etiqueta: selecciona el carril
    {
        const int r = (int) std::floor ((e.position.y - headerH) / rh);
        if (r >= 0 && r < P::numRows && onSelectRow) onSelectRow (r);
        return;
    }

    int r, c;
    if (! cellAt (e.position, r, c, false)) return;

    dragging   = true;
    paintValue = e.mods.isRightButtonDown() ? false : ! proc.getCell (r, c);   // 1er clic decide: pintar o borrar
    proc.setCell (r, c, paintValue);
    lastRow = r; lastCol = c;
    if (onSelectRow) onSelectRow (r);
    repaint();
}

void PatternGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    int r, c;
    cellAt (e.position, r, c, true);

    if (r == lastRow && lastCol >= 0)                       // rellena los pasos intermedios si el raton va rapido
        for (int k = juce::jmin (c, lastCol); k <= juce::jmax (c, lastCol); ++k)
            proc.setCell (r, k, paintValue);
    else
        proc.setCell (r, c, paintValue);

    lastRow = r; lastCol = c;
    repaint();
}

void PatternGrid::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    const float cw = (area.getWidth()  - labelW)  / (float) P::numSteps;
    const float rh = (area.getHeight() - headerH) / (float) P::numRows;

    const float pos     = proc.playPos.load();
    const int   curStep = juce::jlimit (0, P::numSteps - 1, (int) pos);
    const bool  playing = proc.hostPlaying.load();

    g.setFont (10.f);                                                       // numeros de pulso
    g.setColour (Palette::textDim);
    for (int c = 0; c < P::numSteps; c += 4)
        g.drawText (juce::String ((c / 4) % 4 + 1), juce::Rectangle<float> (labelW + c * cw + 3.f, 0.f, cw * 4.f, (float) headerH),
                    juce::Justification::centredLeft);

    for (int r = 0; r < P::numRows; ++r)
    {
        const auto col = Palette::rowColour (r);
        const juce::Rectangle<float> labelRect (2.f, headerH + r * rh + 1.f, (float) labelW - 6.f, rh - 2.f);

        if (r == selectedRow)                                               // carril seleccionado
        {
            g.setColour (col.withAlpha (0.16f));
            g.fillRoundedRectangle (labelRect, 4.f);
            g.setColour (col.withAlpha (0.8f));
            g.drawRoundedRectangle (labelRect, 4.f, 1.f);
        }
        g.setColour (col);
        g.fillEllipse (labelRect.getX() + 6.f, labelRect.getCentreY() - 3.f, 6.f, 6.f);
        g.setFont (10.f);
        g.setColour (r == selectedRow ? juce::Colours::white : col);
        g.drawText (rowNames[r], labelRect.withTrimmedLeft (18.f), juce::Justification::centredLeft);

        for (int c = 0; c < P::numSteps; ++c)
        {
            auto cell = juce::Rectangle<float> (labelW + c * cw, headerH + r * rh, cw, rh).reduced (1.f, 1.5f);
            if (proc.getCell (r, c))
            {
                g.setGradientFill (juce::ColourGradient (col.brighter (0.2f), 0.f, cell.getY(),
                                                         col.darker (0.3f),   0.f, cell.getBottom(), false));
                g.fillRoundedRectangle (cell, 3.f);
                if (c == curStep && playing)
                {
                    g.setColour (juce::Colours::white.withAlpha (0.35f));
                    g.fillRoundedRectangle (cell, 3.f);
                }
            }
            else
            {
                g.setColour ((c / 4) % 2 == 0 ? Palette::cellOff : Palette::cellBeat);
                g.fillRoundedRectangle (cell, 3.f);
            }
        }
    }

    g.setColour (Palette::panelEdge.brighter (0.4f));                       // separador de compas
    g.fillRect (labelW + 16.f * cw - 0.5f, (float) headerH, 1.f, area.getHeight() - headerH);

    const float x = labelW + pos * cw;                                      // cabezal luminoso
    const float a = playing ? 1.f : 0.3f;
    g.setColour (Palette::cyan.withAlpha (0.10f * a));
    g.fillRect (labelW + (float) curStep * cw, (float) headerH, cw, area.getHeight() - headerH);
    g.setColour (Palette::cyan.withAlpha (0.12f * a));
    g.fillRect (x - 7.f, (float) headerH, 14.f, area.getHeight() - headerH);
    g.setColour (Palette::cyan.withAlpha (0.28f * a));
    g.fillRect (x - 3.f, (float) headerH, 6.f, area.getHeight() - headerH);
    g.setColour (Palette::cyan.withAlpha (a));
    g.fillRect (x - 1.f, (float) headerH, 2.f, area.getHeight() - headerH);
}

//==============================================================================
//  ModLane
//==============================================================================
int ModLane::colAt (float x) const
{
    return juce::jlimit (0, P::numSteps - 1, (int) std::floor ((x - PatternGrid::labelW) / cellW()));
}

float ModLane::valueAt (float y) const
{
    const float top = 6.f, h = (float) getHeight() - 12.f;
    return juce::jlimit (0.f, 1.f, 1.f - (y - top) / h);
}

void ModLane::applyAt (const juce::MouseEvent& e, bool isDown)
{
    const int c = colAt (e.position.x);
    const float v = e.mods.isRightButtonDown() ? 0.5f : valueAt (e.position.y);

    if (! isDown && lastCol >= 0 && lastCol != c)           // interpola entre columnas para curvas suaves
    {
        const int a = juce::jmin (c, lastCol), b = juce::jmax (c, lastCol);
        for (int k = a; k <= b; ++k)
        {
            const float t = (float) (k - lastCol) / (float) (c - lastCol);
            proc.setMod (k, lastVal + (v - lastVal) * t);
        }
    }
    else
        proc.setMod (c, v);

    lastCol = c; lastVal = v;
    repaint();
}

void ModLane::mouseDown (const juce::MouseEvent& e)
{
    if (e.position.x < PatternGrid::labelW) return;
    dragging = true;
    applyAt (e, true);
}

void ModLane::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging) applyAt (e, false);
}

void ModLane::paint (juce::Graphics& g)
{
    const float cw = cellW();
    const float top = 6.f, h = (float) getHeight() - 12.f;
    const float pos = proc.playPos.load();
    const int curStep = juce::jlimit (0, P::numSteps - 1, (int) pos);
    const bool playing = proc.hostPlaying.load();

    for (int c = 0; c < P::numSteps; ++c)
    {
        auto slot = juce::Rectangle<float> (PatternGrid::labelW + c * cw, top, cw, h).reduced (1.f, 0.f);
        g.setColour ((c / 4) % 2 == 0 ? Palette::cellOff.darker (0.15f) : Palette::cellBeat.darker (0.15f));
        g.fillRoundedRectangle (slot, 2.f);

        const float v = proc.getMod (c);
        auto bar = slot.withTop (slot.getBottom() - v * h);
        g.setGradientFill (juce::ColourGradient (Palette::cyan, 0.f, bar.getY(),
                                                 Palette::cyan.darker (0.7f), 0.f, slot.getBottom(), false));
        g.fillRoundedRectangle (bar, 2.f);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.fillRect (bar.getX(), bar.getY(), bar.getWidth(), 2.f);
    }

    g.setColour (Palette::amber.withAlpha (0.55f));                         // linea neutra (0.5 = sin modulacion)
    const float yMid = top + h * 0.5f;
    for (float x = PatternGrid::labelW; x < (float) getWidth(); x += 8.f)
        g.fillRect (x, yMid - 0.5f, 4.f, 1.f);

    const float x = PatternGrid::labelW + pos * cw;                         // cabezal
    const float a = playing ? 1.f : 0.3f;
    g.setColour (Palette::cyan.withAlpha (0.10f * a));
    g.fillRect (PatternGrid::labelW + (float) curStep * cw, top, cw, h);
    g.setColour (Palette::cyan.withAlpha (0.25f * a));
    g.fillRect (x - 3.f, top, 6.f, h);
    g.setColour (Palette::cyan.withAlpha (a));
    g.fillRect (x - 1.f, top, 2.f, h);
}

//==============================================================================
//  KnobComponent
//==============================================================================
KnobComponent::KnobComponent (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID,
                              const juce::String& title, juce::Colour accentColour, bool smallKnob)
    : titleText (title), accent (accentColour), isSmall (smallKnob)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setMouseDragSensitivity (200);
    addAndMakeVisible (slider);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramID, slider);
    slider.onValueChange = [this] { repaint(); };
}

void KnobComponent::resized()
{
    auto b = getLocalBounds();
    const int labelH = isSmall ? 12 : 14;
    b.removeFromTop (labelH);
    b.removeFromBottom (labelH);
    const int d = juce::jmin (b.getWidth(), b.getHeight());
    slider.setBounds (b.withSizeKeepingCentre (d, d));
}

void KnobComponent::paint (juce::Graphics& g)
{
    const int labelH = isSmall ? 12 : 14;
    g.setFont (isSmall ? 10.f : 11.f);
    g.setColour (Palette::text);
    g.drawText (titleText.toUpperCase(), getLocalBounds().removeFromTop (labelH), juce::Justification::centred);
    g.setColour (accent.brighter (0.2f));
    g.drawText (slider.getTextFromValue (slider.getValue()), getLocalBounds().removeFromBottom (labelH),
                juce::Justification::centred);
}

//==============================================================================
//  PresetBar
//==============================================================================
void PresetBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (Palette::panel.darker (0.3f));
    g.fillRoundedRectangle (r, 6.f);
    g.setColour (hover == 1 ? Palette::amber : Palette::panelEdge);
    g.drawRoundedRectangle (r, 6.f, 1.f);

    auto arrow = [&] (float cx, bool left, bool lit)
    {
        juce::Path t;
        const float cy = r.getCentreY(), s = 5.f;
        if (left) t.addTriangle (cx + s * 0.6f, cy - s, cx + s * 0.6f, cy + s, cx - s * 0.8f, cy);
        else      t.addTriangle (cx - s * 0.6f, cy - s, cx - s * 0.6f, cy + s, cx + s * 0.8f, cy);
        g.setColour (lit ? Palette::amber : Palette::text);
        g.fillPath (t);
    };
    arrow (15.f, true,  hover == 0);
    arrow ((float) getWidth() - 15.f, false, hover == 2);

    const int idx = proc.getCurrentPresetIndex();
    juce::String style = idx >= 0 ? proc.getPreset (idx).style.toUpperCase() : juce::String();

    auto mid = getLocalBounds().reduced (34, 0);
    g.setFont (14.f);
    g.setColour (juce::Colours::white);
    g.drawText (proc.getCurrentPresetLabel(), mid.withTrimmedRight (110), juce::Justification::centredLeft, true);
    g.setFont (10.f);
    g.setColour (Palette::textDim);
    g.drawText (style, mid.removeFromRight (110), juce::Justification::centredRight, true);
}

void PresetBar::mouseDown (const juce::MouseEvent& e)
{
    switch (zoneAt (e.x))
    {
        case 0:  proc.stepPreset (-1); break;
        case 2:  proc.stepPreset (+1); break;
        default: if (onOpen) onOpen(); break;
    }
    repaint();
}

//==============================================================================
//  PresetBrowser
//==============================================================================
PresetBrowser::PresetBrowser (TexturaProcessor& p, std::function<void()> closeFn)
    : proc (p), closeCallback (std::move (closeFn))
{
    setWantsKeyboardFocus (true);

    styleList.setModel (&styleModel);
    presetList.setModel (&presetModel);
    for (auto* l : { &styleList, &presetList })
    {
        l->setRowHeight (22);
        l->setColour (juce::ListBox::backgroundColourId, Palette::bg);
        l->setColour (juce::ListBox::outlineColourId, Palette::panelEdge);
        l->setOutlineThickness (1);
        addAndMakeVisible (*l);
    }

    search.setTextToShowWhenEmpty ("Search name, style, key or effect...", Palette::textDim);
    search.setColour (juce::TextEditor::backgroundColourId, Palette::bg);
    search.setColour (juce::TextEditor::textColourId, juce::Colours::white);
    search.setColour (juce::TextEditor::outlineColourId, Palette::panelEdge);
    search.setColour (juce::TextEditor::focusedOutlineColourId, Palette::amber);
    search.onTextChange = [this] { refresh(); };
    search.onEscapeKey  = [this] { if (search.isEmpty()) close(); else search.clear(); };
    search.onReturnKey  = [this] { close(); };
    addAndMakeVisible (search);

    closeButton.onClick  = [this] { close(); };
    saveButton.onClick   = [this] { askSave(); };
    folderButton.onClick = [] { TexturaProcessor::getUserPresetDir().createDirectory();
                                TexturaProcessor::getUserPresetDir().revealToUser(); };
    for (auto* b : { &closeButton, &saveButton, &folderButton }) addAndMakeVisible (*b);
}

PresetBrowser::~PresetBrowser()
{
    styleList.setModel (nullptr);
    presetList.setModel (nullptr);
}

void PresetBrowser::open()
{
    styles = proc.getStyles();
    styleList.updateContent();
    ignoreSelection = true;
    styleList.selectRow (0);
    ignoreSelection = false;
    search.clear();
    refresh();
    search.grabKeyboardFocus();
}

void PresetBrowser::refresh()
{
    const int sRow = styleList.getSelectedRow();
    const juce::String styleFilter = (sRow > 0 && sRow - 1 < styles.size()) ? styles[sRow - 1] : juce::String();
    const auto q = search.getText().trim().toLowerCase();

    shown.clear();
    for (int i = 0; i < proc.getNumPresets(); ++i)
    {
        const auto& p = proc.getPreset (i);
        if (styleFilter.isNotEmpty() && p.style != styleFilter) continue;
        if (q.isNotEmpty())
        {
            juce::String hay = (p.name + " " + p.style + " " + p.key).toLowerCase();
            for (int r = 0; r < P::numRows; ++r)                       // buscar por efecto usado
                if (p.rows[(size_t) r] != 0) hay += " " + juce::String (rowNames[r]).toLowerCase();
            if (! hay.contains (q)) continue;
        }
        shown.push_back (i);
    }

    presetList.updateContent();
    ignoreSelection = true;
    presetList.deselectAllRows();
    for (size_t k = 0; k < shown.size(); ++k)
        if (shown[k] == proc.getCurrentPresetIndex()) { presetList.selectRow ((int) k); presetList.scrollToEnsureRowIsOnscreen ((int) k); }
    ignoreSelection = false;
    repaint();
}

void PresetBrowser::StyleModel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool sel)
{
    if (sel) { g.setColour (Palette::amber); g.fillRect (0, 0, w, h); }
    g.setFont (11.5f);
    g.setColour (sel ? juce::Colours::black : Palette::text);
    const juce::String name = row == 0 ? juce::String ("ALL STYLES") : o.styles[row - 1].toUpperCase();
    g.drawText (name, 10, 0, w - 20, h, juce::Justification::centredLeft);
}

void PresetBrowser::PresetModel::selectedRowsChanged (int last)
{
    if (o.ignoreSelection || last < 0 || last >= (int) o.shown.size()) return;
    o.proc.loadPreset (o.shown[(size_t) last]);
    o.repaint();
}

void PresetBrowser::PresetModel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool sel)
{
    if (row < 0 || row >= (int) o.shown.size()) return;
    const int idx = o.shown[(size_t) row];
    const auto& p = o.proc.getPreset (idx);

    if (sel) { g.setColour (Palette::amber); g.fillRect (0, 0, w, h); }
    else if (row % 2) { g.setColour (Palette::panel.withAlpha (0.5f)); g.fillRect (0, 0, w, h); }

    const auto txt = sel ? juce::Colours::black : juce::Colours::white;
    const auto dim = sel ? juce::Colours::black.withAlpha (0.7f) : Palette::textDim;

    g.setFont (10.f);
    g.setColour (dim);
    g.drawText (juce::String (idx + 1), 6, 0, 30, h, juce::Justification::centredLeft);
    g.setFont (13.f);
    g.setColour (txt);
    g.drawText (p.name, 40, 0, 200, h, juce::Justification::centredLeft, true);
    g.setFont (10.f);
    g.setColour (dim);
    g.drawText (p.style.toUpperCase(), 250, 0, 120, h, juce::Justification::centredLeft, true);
    g.drawText (p.key.toUpperCase(), 375, 0, 80, h, juce::Justification::centredLeft, true);

    const float x0 = (float) w - 3.f * P::numSteps - 12.f;                // vista previa del patron
    for (int r = 0; r < P::numRows; ++r)
        for (int c = 0; c < P::numSteps; ++c)
            if ((p.rows[(size_t) r] >> c) & 1u)
            {
                g.setColour (sel ? juce::Colours::black.withAlpha (0.75f) : Palette::rowColour (r));
                g.fillRect (x0 + 3.f * (float) c, 3.f + 2.0f * (float) r, 2.5f, 1.6f);
            }
}

void PresetBrowser::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.62f));
    auto panel = getLocalBounds().reduced (24).toFloat();
    g.setColour (Palette::panel);
    g.fillRoundedRectangle (panel, 10.f);
    g.setColour (Palette::panelEdge);
    g.drawRoundedRectangle (panel.reduced (0.5f), 10.f, 1.f);

    g.setFont (20.f);
    g.setColour (juce::Colours::white);
    g.drawText ("PRESETS", (int) panel.getX() + 16, (int) panel.getY() + 8, 140, 28, juce::Justification::centredLeft);
    g.setFont (10.5f);
    g.setColour (Palette::textDim);
    g.drawText (juce::String (proc.getNumPresets()) + " PRESETS  -  " + juce::String ((int) shown.size()) + " FOUND",
                (int) panel.getX() + 130, (int) panel.getY() + 8, 260, 28, juce::Justification::centredLeft);
    g.drawText ("CLICK: LOAD    ENTER / DOUBLE CLICK: CLOSE    ESC: CLOSE",
                (int) panel.getX() + 16, (int) panel.getBottom() - 38, 420, 24, juce::Justification::centredLeft);
}

void PresetBrowser::resized()
{
    auto panel = getLocalBounds().reduced (24);
    closeButton.setBounds (panel.getRight() - 16 - 26, panel.getY() + 10, 26, 26);
    search.setBounds (panel.getX() + 16, panel.getY() + 44, 320, 26);
    styleList.setBounds (panel.getX() + 16, panel.getY() + 82, 170, panel.getHeight() - 82 - 48);
    presetList.setBounds (panel.getX() + 200, panel.getY() + 82, panel.getWidth() - 216, panel.getHeight() - 82 - 48);
    saveButton.setBounds (panel.getRight() - 16 - 110, panel.getBottom() - 38, 110, 26);
    folderButton.setBounds (panel.getRight() - 16 - 110 - 8 - 80, panel.getBottom() - 38, 80, 26);
}

bool PresetBrowser::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { close(); return true; }
    return false;
}

void PresetBrowser::askSave()
{
    auto* w = new juce::AlertWindow ("Save preset", "Name your preset and pick a style.", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", proc.getCurrentPresetLabel() == "Init" ? juce::String ("My preset") : proc.getCurrentPresetLabel() + " (edit)", "Name:");
    w->addComboBox ("style", proc.getStyles(), "Style:");
    w->getComboBoxComponent ("style")->setText ("User", juce::dontSendNotification);
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<PresetBrowser> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int result)
    {
        if (result != 1 || safe == nullptr) return;
        const auto name  = w->getTextEditorContents ("name");
        const auto style = w->getComboBoxComponent ("style")->getText();
        if (safe->proc.saveUserPreset (name, style))
        {
            safe->styles = safe->proc.getStyles();
            safe->styleList.updateContent();
            safe->refresh();
        }
    }), true);
}

//==============================================================================
//  TexturaEditor
//==============================================================================
namespace
{
    struct KnobDef { const char* id; const char* title; };
    const std::vector<KnobDef> rowDefs[P::numRows] = {
        { { "cutoff", "Cutoff" }, { "res", "Resonance" }, { "filterType", "Type" } },
        { { "stutterRate", "Rate" }, { "stutterDir", "Direction" } },
        { { "pulsarRate", "Rate" }, { "pulsarDepth", "Depth" }, { "pulsarShape", "Shape" } },
        { { "drive", "Drive" }, { "tapeStop", "Tape Stop" }, { "wow", "Wow" }, { "dust", "Dust" } },
        { { "chorusRate", "Rate" }, { "chorusDepth", "Depth" }, { "chorusMix", "Mix" } },
        { { "resKey", "Key" }, { "resChord", "Chord" }, { "resOct", "Octave" }, { "resDecay", "Decay" }, { "resTone", "Tone" } },
        { { "delayTime", "Time" }, { "feedback", "Feedback" }, { "modRate", "Mod Rate" }, { "modDepth", "Mod Depth" }, { "tone", "Tone" } },
        { { "nebSize", "Size" }, { "nebDamp", "Damping" }, { "nebLevel", "Level" } } };

    const char* rowDesc[P::numRows] = { "Resonant filter  -  LP / BP / HP", "Capture and repeat the last slice",
                                        "Tempo-synced tremolo / gate", "Drive, tape stop, wow and vinyl dust",
                                        "3-voice stereo ensemble", "Pitched combs tuned to a chord",
                                        "Modulated delay  -  parallel send", "Reverb  -  parallel send" };
}

TexturaEditor::TexturaEditor (TexturaProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p), grid (p), lane (p), presetBar (p),
      browser (p, [this] { browser.setVisible (false); })
{
    setLookAndFeel (&laf);

    addAndMakeVisible (grid);
    addAndMakeVisible (lane);
    addAndMakeVisible (presetBar);

    addAndMakeVisible (diceButton);
    diceButton.onClick = [this] { proc.randomizePattern(); repaint(); };
    addAndMakeVisible (clearButton);
    clearButton.onClick = [this] { proc.clearPattern(); repaint(); };

    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("modTarget")))
        targetBox.addItemList (choice->choices, 1);
    addAndMakeVisible (targetBox);
    targetAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "modTarget", targetBox);

    for (int r = 0; r < P::numRows; ++r)
        for (auto& d : rowDefs[r])
        {
            rowKnobs[r].push_back (std::make_unique<KnobComponent> (proc.apvts, d.id, d.title, Palette::rowColour (r), false));
            addChildComponent (*rowKnobs[r].back());
        }

    globalKnobs.push_back (std::make_unique<KnobComponent> (proc.apvts, "mix",    "Dry / Wet",  Palette::amber, false));
    globalKnobs.push_back (std::make_unique<KnobComponent> (proc.apvts, "modAmt", "Mod Amount", Palette::cyan,  false));
    for (auto& k : globalKnobs) addAndMakeVisible (*k);

    grid.onSelectRow = [this] (int r) { selectRow (r); };
    presetBar.onOpen = [this] { showBrowser(); };

    addChildComponent (browser);
    setSize (850, 520);
    selectRow (0);
    startTimerHz (30);
}

TexturaEditor::~TexturaEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void TexturaEditor::showBrowser()
{
    browser.open();
    browser.setVisible (true);
    browser.toFront (true);
}

void TexturaEditor::selectRow (int r)
{
    selectedRow = juce::jlimit (0, P::numRows - 1, r);
    for (int i = 0; i < P::numRows; ++i)
        for (auto& k : rowKnobs[i]) k->setVisible (i == selectedRow);
    grid.setSelectedRow (selectedRow);
    repaint (bottomPanel);
}

void TexturaEditor::timerCallback()
{
    grid.repaint();
    lane.repaint();
    presetBar.repaint();
}

void TexturaEditor::paint (juce::Graphics& g)
{
    g.fillAll (Palette::bg);

    for (auto r : { gridPanel, modPanel, bottomPanel })
    {
        g.setColour (Palette::panel);
        g.fillRoundedRectangle (r.toFloat(), 8.f);
        g.setColour (Palette::panelEdge);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 8.f, 1.f);
    }

    g.setFont (22.f);                                                        // cabecera
    g.setColour (juce::Colours::white);
    g.drawText ("TEXTURA", 16, 8, 100, 30, juce::Justification::centredLeft);
    g.setColour (Palette::amber);
    g.drawText ("FX", 108, 8, 40, 30, juce::Justification::centredLeft);

    g.setFont (11.f);
    g.setColour (Palette::cyan);
    g.drawText ("MOD", modPanel.getX() + 6, modPanel.getY() + 8, 60, 16, juce::Justification::centredLeft);

    // panel inferior: efecto seleccionado + globales
    const auto col = Palette::rowColour (selectedRow);
    const int x = bottomPanel.getX(), y = bottomPanel.getY();
    g.setFont (46.f);
    g.setColour (col);
    g.drawText (juce::String (selectedRow + 1), x + 16, y + 12, 50, 52, juce::Justification::centredLeft);
    g.setFont (17.f);
    g.setColour (juce::Colours::white);
    g.drawText (rowNames[selectedRow], x + 16, y + 66, 140, 24, juce::Justification::centredLeft);
    g.setFont (10.5f);
    g.setColour (Palette::textDim);
    g.drawFittedText (rowDesc[selectedRow], x + 16, y + 92, 128, 40, juce::Justification::topLeft, 3);
    g.setColour (Palette::panelEdge);
    g.fillRect (x + 152, y + 16, 1, bottomPanel.getHeight() - 32);
    g.fillRect (bottomPanel.getRight() - 214, y + 16, 1, bottomPanel.getHeight() - 32);
    g.setFont (10.f);
    g.setColour (Palette::textDim);
    g.drawText ("GLOBAL", bottomPanel.getRight() - 200, y + 6, 80, 14, juce::Justification::centredLeft);
}

void TexturaEditor::resized()
{
    diceButton.setBounds (getWidth() - 12 - 34, 8, 34, 34);
    clearButton.setBounds (getWidth() - 12 - 34 - 8 - 64, 12, 64, 26);
    presetBar.setBounds (190, 10, 400, 30);

    gridPanel   = { 12, 50, 826, 198 };
    modPanel    = { 12, 254, 826, 76 };
    bottomPanel = { 12, 336, 826, 174 };

    grid.setBounds (gridPanel.reduced (8, 4));
    lane.setBounds (modPanel.reduced (8, 0));
    targetBox.setBounds (modPanel.getX() + 8, modPanel.getY() + 30, 64, 22);

    const int kw = 88, kh = 112;
    for (int r = 0; r < P::numRows; ++r)
        for (size_t i = 0; i < rowKnobs[r].size(); ++i)
            rowKnobs[r][i]->setBounds (bottomPanel.getX() + 166 + (int) i * (kw + 2), bottomPanel.getY() + 34, kw, kh);

    for (size_t i = 0; i < globalKnobs.size(); ++i)
        globalKnobs[i]->setBounds (bottomPanel.getRight() - 204 + (int) i * (kw + 6), bottomPanel.getY() + 34, kw, kh);

    browser.setBounds (getLocalBounds());
}
