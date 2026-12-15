#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
namespace Palette
{
    inline const juce::Colour bg        { 0xff181A1F };
    inline const juce::Colour panel     { 0xff1F2229 };
    inline const juce::Colour panelEdge { 0xff30343D };
    inline const juce::Colour cellOff   { 0xff2A2E37 };
    inline const juce::Colour cellBeat  { 0xff333845 };
    inline const juce::Colour text      { 0xffAEB4C0 };
    inline const juce::Colour textDim   { 0xff6B7280 };
    inline const juce::Colour amber     { 0xffFF7A00 };
    inline const juce::Colour cyan      { 0xff00E5FF };

    // un color por carril: Filter, Stutter, Pulsar, Tape, Chorus, Resonator, Delay, Nebula
    inline juce::Colour rowColour (int row)
    {
        static const juce::Colour c[8] = { juce::Colour (0xffFF7A00), juce::Colour (0xff00E5FF), juce::Colour (0xffFFD23F),
                                           juce::Colour (0xffFF5C6C), juce::Colour (0xffC77DFF), juce::Colour (0xff3DDC97),
                                           juce::Colour (0xff4DA3FF), juce::Colour (0xffFF7AC6) };
        return c[juce::jlimit (0, 7, row)];
    }
}

//==============================================================================
class CustomLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CustomLookAndFeel()
    {
        using namespace Palette;
        setColour (juce::ComboBox::backgroundColourId, panel.darker (0.3f));
        setColour (juce::ComboBox::outlineColourId,    panelEdge);
        setColour (juce::ComboBox::textColourId,       text);
        setColour (juce::ComboBox::arrowColourId,      amber);
        setColour (juce::PopupMenu::backgroundColourId,            panel);
        setColour (juce::PopupMenu::textColourId,                  text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, amber);
        setColour (juce::PopupMenu::highlightedTextColourId,       juce::Colours::black);
        setColour (juce::TextButton::textColourOffId, text);
        setColour (juce::TextButton::textColourOnId,  text);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                           float startAngle, float endAngle, juce::Slider& slider) override
    {
        auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (2.f);
        const float radius    = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto  centre    = bounds.getCentre();
        const float lineW     = juce::jmax (3.f, radius * 0.14f);
        const float arcR      = radius - lineW * 0.5f;
        const float bodyR     = arcR - lineW * 0.5f - 3.f;
        const float angle     = startAngle + pos * (endAngle - startAngle);
        const auto  accent    = slider.findColour (juce::Slider::rotarySliderFillColourId);

        // cuerpo de la perilla
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3B4050), centre.x, centre.y - bodyR,
                                                 juce::Colour (0xff1D2027), centre.x, centre.y + bodyR, false));
        g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.f, bodyR * 2.f);
        g.setColour (juce::Colour (0xff0E1013));
        g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.f, bodyR * 2.f, 1.5f);

        // pista del arco
        juce::Path track;
        track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.f, startAngle, endAngle, true);
        g.setColour (juce::Colour (0xff2B2F38));
        g.strokePath (track, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // arco de valor (con brillo)
        if (pos > 0.001f)
        {
            juce::Path value;
            value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.f, startAngle, angle, true);
            g.setColour (accent.withAlpha (0.25f));
            g.strokePath (value, juce::PathStrokeType (lineW + 4.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (accent);
            g.strokePath (value, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // indicador
        juce::Path pointer;
        pointer.addRoundedRectangle (-1.6f, -bodyR + 3.f, 3.2f, bodyR * 0.42f, 1.6f);
        g.setColour (juce::Colours::white.withAlpha (0.92f));
        g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                               bool highlighted, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        auto fill = Palette::panel.darker (0.25f);
        if (highlighted) fill = fill.brighter (0.12f);
        if (down)        fill = fill.brighter (0.22f);
        g.setColour (fill);
        g.fillRoundedRectangle (r, 5.f);
        g.setColour (highlighted ? Palette::amber : Palette::panelEdge);
        g.drawRoundedRectangle (r, 5.f, 1.f);
    }
};
