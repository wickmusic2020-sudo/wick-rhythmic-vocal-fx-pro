#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Paleta unica: cambia aqui los colores para re-skinear todo el plugin.
namespace Theme
{
    inline const juce::Colour bgTop    { 0xff0a0a10 };
    inline const juce::Colour bgBottom { 0xff1a1226 };
    inline const juce::Colour panel    { 0xff13121a };
    inline const juce::Colour field    { 0xff0e0d14 };
    inline const juce::Colour edge     { 0xff2c2840 };
    inline const juce::Colour accent   { 0xff9b5cff };
    inline const juce::Colour accent2  { 0xffff4fa3 };
    inline const juce::Colour text     { 0xffeae7f7 };
    inline const juce::Colour dim      { 0xff8a85a6 };
    inline const juce::Colour rec      { 0xffff3b4e };

    inline juce::Font font (float size, bool bold = true)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    }
}

class WickLookAndFeel : public juce::LookAndFeel_V4
{
public:
    WickLookAndFeel()
    {
        setColour (juce::Slider::textBoxTextColourId, Theme::dim);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        using namespace juce;
        auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
        const float r = jmin (b.getWidth(), b.getHeight()) / 2.0f;
        const auto c = b.getCentre();
        const float ang = startAngle + pos * (endAngle - startAngle);

        Path track;  track.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, endAngle, true);
        g.setColour (Theme::edge);
        g.strokePath (track, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));

        Path val;  val.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, ang, true);
        g.setColour (Theme::accent.withAlpha (0.22f));
        g.strokePath (val, PathStrokeType (10.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (Theme::accent);
        g.strokePath (val, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));

        const float kr = r * 0.66f;
        g.setGradientFill (ColourGradient (Colour (0xff302c42), c.x, c.y - kr, Colour (0xff0d0c13), c.x, c.y + kr, false));
        g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
        g.setColour (Theme::edge.brighter (0.2f));
        g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.2f);

        Path p;  p.addRoundedRectangle (-1.6f, -kr + 3.0f, 3.2f, kr * 0.45f, 1.5f);
        g.setColour (Theme::text);
        g.fillPath (p, AffineTransform::rotation (ang).translated (c.x, c.y));
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hover, bool) override
    {
        using namespace juce;
        auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const bool on = b.getToggleState();
        if (on)
        {
            g.setColour (Theme::accent.withAlpha (0.25f));
            g.fillRoundedRectangle (r.expanded (2.0f), 10.0f);
            g.setGradientFill (ColourGradient (Theme::accent, r.getX(), r.getY(), Theme::accent2, r.getRight(), r.getBottom(), false));
            g.fillRoundedRectangle (r, 8.0f);
        }
        else
        {
            g.setColour (hover ? Theme::edge.brighter (0.15f) : Theme::field);
            g.fillRoundedRectangle (r, 8.0f);
            g.setColour (Theme::edge);
            g.drawRoundedRectangle (r, 8.0f, 1.2f);
        }
        g.setColour (on ? Colours::white : Theme::dim);
        g.setFont (Theme::font (13.0f));
        g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg, bool hover, bool down) override
    {
        using namespace juce;
        auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        auto c = bg;
        if (down) c = c.darker (0.2f); else if (hover) c = c.brighter (0.12f);
        g.setColour (c.withAlpha (0.22f));
        g.fillRoundedRectangle (r.expanded (2.0f), 11.0f);
        g.setColour (c);
        g.fillRoundedRectangle (r, 9.0f);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setColour (juce::Colours::white);
        g.setFont (Theme::font (15.0f));
        g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
    }
};
