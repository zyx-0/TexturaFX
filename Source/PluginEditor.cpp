#include "PluginEditor.h"

using P = TexturaProcessor;

//==============================================================================
//  PatternGrid
//==============================================================================
bool PatternGrid::cellAt (juce::Point<float> p, int& row, int& col, bool clampToBounds) const
{
    const float cw = ((float) getWidth() - labelW) / (float) P::numSteps;
    const float rh = ((float) getHeight() - headerH) / (float) P::numRows;
    int c = (int) std::floor ((p.x - labelW) / cw);
    int r = (int) std::floor ((p.y - headerH) / rh);

    if (! clampToBounds && (c < 0 || c >= P::numSteps || r < 0 || r >= P::numRows))
        return false;

    col = juce::jlimit (0, P::numSteps - 1, c);
    row = juce::jlimit (0, P::numRows - 1, r);
    return true;
}

void PatternGrid::mouseDown (const juce::MouseEvent& e)
{
    int r, c;
    if (! cellAt (e.position, r, c, false)) return;

    dragging   = true;
    paintValue = e.mods.isRightButtonDown() ? false : ! proc.getCell (r, c);   // 1er clic decide: pintar o borrar
    proc.setCell (r, c, paintValue);
    lastRow = r; lastCol = c;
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
    static const char* names[P::numRows] = { "FILTER", "STUTTER", "TAPE", "DELAY" };

    const float pos     = proc.playPos.load();
    const int   curStep = juce::jlimit (0, P::numSteps - 1, (int) pos);
    const bool  playing = proc.hostPlaying.load();

    // numeros de pulso
    g.setFont (10.f);
    g.setColour (Palette::textDim);
    for (int c = 0; c < P::numSteps; c += 4)
        g.drawText (juce::String ((c / 4) % 4 + 1), juce::Rectangle<float> (labelW + c * cw + 3.f, 0.f, cw * 4.f, (float) headerH),
                    juce::Justification::centredLeft);

    for (int r = 0; r < P::numRows; ++r)
    {
        // etiqueta de fila
        g.setFont (11.f);
        g.setColour (rowColour (r));
        g.drawText (names[r], juce::Rectangle<float> (6.f, headerH + r * rh, (float) labelW - 8.f, rh), juce::Justification::centredLeft);

        for (int c = 0; c < P::numSteps; ++c)
        {
            auto cell = juce::Rectangle<float> (labelW + c * cw, headerH + r * rh, cw, rh).reduced (1.f, 2.f);
            if (proc.getCell (r, c))
            {
                const auto col = rowColour (r);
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

    // separador de compas
    g.setColour (Palette::panelEdge.brighter (0.4f));
    g.fillRect (labelW + 16.f * cw - 0.5f, (float) headerH, 1.f, area.getHeight() - headerH);

    // cabezal luminoso
    const float x = labelW + pos * cw;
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
    float v = e.mods.isRightButtonDown() ? 0.5f : valueAt (e.position.y);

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
        g.fillRect (bar.getX(), bar.getY(), bar.getWidth(), 2.f);          // "cap" brillante
    }

    // linea neutra (0.5 = sin modulacion)
    g.setColour (Palette::amber.withAlpha (0.55f));
    const float yMid = top + h * 0.5f;
    for (float x = PatternGrid::labelW; x < (float) getWidth(); x += 8.f)
        g.fillRect (x, yMid - 0.5f, 4.f, 1.f);

    // cabezal
    const float x = PatternGrid::labelW + pos * cw;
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
//  TexturaEditor
//==============================================================================
TexturaEditor::TexturaEditor (TexturaProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p), grid (p), lane (p)
{
    setLookAndFeel (&laf);

    addAndMakeVisible (grid);
    addAndMakeVisible (lane);

    addAndMakeVisible (diceButton);
    diceButton.onClick = [this] { proc.randomizePattern(); repaint(); };

    addAndMakeVisible (clearButton);
    clearButton.onClick = [this] { proc.clearPattern(); repaint(); };

    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("modTarget")))
        targetBox.addItemList (choice->choices, 1);
    addAndMakeVisible (targetBox);
    targetAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "modTarget", targetBox);

    const auto A = Palette::amber, C = Palette::cyan;
    auto add = [this] (std::vector<std::unique_ptr<KnobComponent>>& v, const char* id, const char* title,
                       juce::Colour col, bool small)
    {
        v.push_back (std::make_unique<KnobComponent> (proc.apvts, id, title, col, small));
        addAndMakeVisible (*v.back());
    };

    add (mainKnobs, "cutoff",      "Filter Cutoff", A, false);
    add (mainKnobs, "stutterRate", "Stutter Rate",  C, false);
    add (mainKnobs, "drive",       "Vinyl Drive",   A, false);
    add (mainKnobs, "delayTime",   "Delay Time",    C, false);
    add (mainKnobs, "feedback",    "Feedback",      C, false);
    add (mainKnobs, "mix",         "Dry / Wet",     A, false);

    add (smallKnobs, "res",       "Resonance", A, true);
    add (smallKnobs, "modAmt",    "Mod Amount", C, true);
    add (smallKnobs, "tapeStop",  "Tape Stop", A, true);
    add (smallKnobs, "modRate",   "Mod Rate",  C, true);
    add (smallKnobs, "modDepth",  "Mod Depth", C, true);
    add (smallKnobs, "tone",      "Delay Tone", C, true);

    setSize (850, 520);
    startTimerHz (30);
}

TexturaEditor::~TexturaEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void TexturaEditor::timerCallback()
{
    grid.repaint();
    lane.repaint();
}

void TexturaEditor::paint (juce::Graphics& g)
{
    g.fillAll (Palette::bg);

    for (auto r : { gridPanel, modPanel, knobPanel })
    {
        g.setColour (Palette::panel);
        g.fillRoundedRectangle (r.toFloat(), 8.f);
        g.setColour (Palette::panelEdge);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 8.f, 1.f);
    }

    // cabecera
    g.setFont (22.f);
    g.setColour (juce::Colours::white);
    g.drawText ("TEXTURA", 16, 8, 100, 30, juce::Justification::centredLeft);
    g.setColour (Palette::amber);
    g.drawText ("FX", 108, 8, 40, 30, juce::Justification::centredLeft);
    g.setFont (10.5f);
    g.setColour (Palette::textDim);
    g.drawText ("32-STEP FX SEQUENCER", 152, 8, 200, 30, juce::Justification::centredLeft);

    // etiquetas de paneles
    g.setFont (11.f);
    g.setColour (Palette::cyan);
    g.drawText ("MOD", modPanel.getX() + 6, modPanel.getY() + 8, 60, 16, juce::Justification::centredLeft);
}

void TexturaEditor::resized()
{
    diceButton.setBounds (getWidth() - 12 - 34, 8, 34, 34);
    clearButton.setBounds (getWidth() - 12 - 34 - 8 - 64, 12, 64, 26);

    gridPanel = { 12, 52, 826, 164 };
    modPanel  = { 12, 222, 826, 92 };
    knobPanel = { 12, 320, 826, 192 };

    grid.setBounds (gridPanel.reduced (8, 4));
    lane.setBounds (modPanel.reduced (8, 0));
    targetBox.setBounds (modPanel.getX() + 8, modPanel.getY() + 30, 64, 22);

    // knobs principales
    const int slotW = knobPanel.getWidth() / 6;
    for (size_t i = 0; i < mainKnobs.size(); ++i)
        mainKnobs[i]->setBounds (knobPanel.getX() + (int) i * slotW + (slotW - 120) / 2, knobPanel.getY() + 8, 120, 96);
    for (size_t i = 0; i < smallKnobs.size(); ++i)
        smallKnobs[i]->setBounds (knobPanel.getX() + (int) i * slotW + (slotW - 120) / 2, knobPanel.getY() + 112, 120, 70);
}
