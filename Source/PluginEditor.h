#pragma once
#include "PluginProcessor.h"
#include "CustomLookAndFeel.h"
#include <functional>

//==============================================================================
//  Rejilla 8 x 32 (clic y arrastre para pintar; clic derecho para borrar)
//==============================================================================
class PatternGrid : public juce::Component
{
public:
    static constexpr int labelW  = 90;
    static constexpr int headerH = 14;

    explicit PatternGrid (TexturaProcessor& p) : proc (p) {}

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp   (const juce::MouseEvent&) override { dragging = false; lastRow = lastCol = -1; }

    void setSelectedRow (int r) { selectedRow = r; repaint(); }
    std::function<void (int)> onSelectRow;

private:
    bool cellAt (juce::Point<float> p, int& row, int& col, bool clampToBounds) const;

    TexturaProcessor& proc;
    bool paintValue = true, dragging = false;
    int lastRow = -1, lastCol = -1, selectedRow = 0;
};

//==============================================================================
//  Carril de modulacion: 32 barras que se dibujan con el raton
//==============================================================================
class ModLane : public juce::Component
{
public:
    explicit ModLane (TexturaProcessor& p) : proc (p) {}

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp   (const juce::MouseEvent&) override { dragging = false; lastCol = -1; }

private:
    float cellW() const { return ((float) getWidth() - PatternGrid::labelW) / (float) TexturaProcessor::numSteps; }
    int   colAt (float x) const;
    float valueAt (float y) const;
    void  applyAt (const juce::MouseEvent& e, bool isDown);

    TexturaProcessor& proc;
    bool dragging = false;
    int lastCol = -1;
    float lastVal = 0.5f;
};

//==============================================================================
//  Perilla con titulo y valor
//==============================================================================
class KnobComponent : public juce::Component
{
public:
    KnobComponent (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID,
                   const juce::String& title, juce::Colour accentColour, bool smallKnob);

    void resized() override;
    void paint (juce::Graphics& g) override;

private:
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::String titleText;
    juce::Colour accent;
    bool isSmall;
};

//==============================================================================
//  Boton "dado" (randomizer)
//==============================================================================
class DiceButton : public juce::Button
{
public:
    DiceButton() : juce::Button ("dice") { setTooltip ("Randomize pattern"); }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.5f);
        g.setColour (down ? Palette::amber.darker (0.2f) : (over ? Palette::panel.brighter (0.18f) : Palette::panel.darker (0.25f)));
        g.fillRoundedRectangle (r, 7.f);
        g.setColour (over || down ? Palette::amber : Palette::panelEdge);
        g.drawRoundedRectangle (r, 7.f, 1.5f);

        g.setColour (down ? juce::Colours::black : Palette::amber);
        const float s = r.getWidth() * 0.22f, rad = r.getWidth() * 0.075f;
        const auto c = r.getCentre();
        const juce::Point<float> pts[5] = { { c.x - s, c.y - s }, { c.x + s, c.y - s }, c,
                                            { c.x - s, c.y + s }, { c.x + s, c.y + s } };
        for (auto& p : pts) g.fillEllipse (p.x - rad, p.y - rad, rad * 2.f, rad * 2.f);
    }
};

//==============================================================================
//  Barra de presets:  <  nombre . estilo  >
//==============================================================================
class PresetBar : public juce::Component
{
public:
    explicit PresetBar (TexturaProcessor& p) : proc (p) {}

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override { hover = zoneAt (e.x); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }

    std::function<void()> onOpen;

private:
    int zoneAt (int x) const { return x < 30 ? 0 : (x > getWidth() - 30 ? 2 : 1); }   // 0 prev, 1 nombre, 2 next
    TexturaProcessor& proc;
    int hover = -1;
};

//==============================================================================
//  Navegador de presets (superpuesto): buscar por nombre, estilo, tonalidad o efecto
//==============================================================================
class PresetBrowser : public juce::Component
{
public:
    PresetBrowser (TexturaProcessor& p, std::function<void()> closeFn);
    ~PresetBrowser() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override {}      // bloquea clics hacia lo que hay debajo
    bool keyPressed (const juce::KeyPress& k) override;
    void open();

private:
    struct StyleModel  : juce::ListBoxModel
    {
        PresetBrowser& o;  explicit StyleModel (PresetBrowser& b) : o (b) {}
        int getNumRows() override { return o.styles.size() + 1; }
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool sel) override;
        void selectedRowsChanged (int) override { o.refresh(); }
    };
    struct PresetModel : juce::ListBoxModel
    {
        PresetBrowser& o;  explicit PresetModel (PresetBrowser& b) : o (b) {}
        int getNumRows() override { return (int) o.shown.size(); }
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool sel) override;
        void selectedRowsChanged (int last) override;
        void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override { o.close(); }
        void returnKeyPressed (int) override { o.close(); }
    };

    void refresh();
    void close() { if (closeCallback) closeCallback(); }
    void askSave();

    TexturaProcessor& proc;
    std::function<void()> closeCallback;
    juce::StringArray styles;
    std::vector<int> shown;
    bool ignoreSelection = false;

    StyleModel styleModel { *this };
    PresetModel presetModel { *this };
    juce::ListBox styleList, presetList;
    juce::TextEditor search;
    juce::TextButton closeButton { "X" }, saveButton { "SAVE AS..." }, folderButton { "FOLDER" };
};

//==============================================================================
class TexturaEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TexturaEditor (TexturaProcessor&);
    ~TexturaEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void selectRow (int r);
    void showBrowser();

private:
    void timerCallback() override;

    TexturaProcessor& proc;
    CustomLookAndFeel laf;

    PatternGrid grid;
    ModLane     lane;
    DiceButton  diceButton;
    PresetBar   presetBar;
    juce::TextButton clearButton { "CLEAR" };
    juce::ComboBox targetBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> targetAttach;

    std::vector<std::unique_ptr<KnobComponent>> rowKnobs[TexturaProcessor::numRows];
    std::vector<std::unique_ptr<KnobComponent>> globalKnobs;
    int selectedRow = 0;

    PresetBrowser browser;
    juce::Rectangle<int> gridPanel, modPanel, bottomPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TexturaEditor)
};
