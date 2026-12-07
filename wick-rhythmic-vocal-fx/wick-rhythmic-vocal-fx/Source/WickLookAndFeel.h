#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Paleta unica: cambia aqui los colores para re-skinear todo el plugin.
namespace Theme
{
    inline const juce::Colour bg          { 0xff08070d };
    inline const juce::Colour panelTop    { 0xff1b1925 };
    inline const juce::Colour panelBottom { 0xff100f17 };
    inline const juce::Colour field       { 0xff0c0b11 };
    inline const juce::Colour accent      { 0xff7b2ff7 };
    inline const juce::Colour accent2     { 0xffb085ff };
    inline const juce::Colour accentDeep  { 0xff4a14b8 };
    inline const juce::Colour text        { 0xffeceaf5 };
    inline const juce::Colour dim         { 0xff8d88a3 };
    inline const juce::Colour rec         { 0xffff3b4e };
    inline constexpr float radius = 14.0f;

    inline juce::Font font (float size, bool bold = false)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    }

    // Panel de cristal oscuro con borde fino y brillo superior.
    inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r)
    {
        using namespace juce;
        g.setGradientFill (ColourGradient (panelTop.withAlpha (0.80f), r.getX(), r.getY(),
                                           panelBottom.withAlpha (0.88f), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, radius);
        g.setColour (Colours::white.withAlpha (0.09f));
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.22f), r.getX() + radius, r.getY(),
                                           Colours::transparentWhite, r.getRight() - radius, r.getY(), false));
        g.fillRect (r.getX() + radius, r.getY(), r.getWidth() - 2.0f * radius, 1.0f);
    }

    inline void drawPill (juce::Graphics& g, juce::Rectangle<float> r, bool on)
    {
        using namespace juce;
        const float rad = r.getHeight() * 0.5f;
        if (on)
        {
            g.setColour (accent.withAlpha (0.30f));
            g.fillRoundedRectangle (r.expanded (3.0f), rad + 3.0f);
            g.setGradientFill (ColourGradient (accent.brighter (0.15f), r.getX(), r.getY(), accentDeep, r.getX(), r.getBottom(), false));
            g.fillRoundedRectangle (r, rad);
            g.setColour (Colours::white.withAlpha (0.18f));
            g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        }
        else
        {
            g.setColour (field.withAlpha (0.85f));
            g.fillRoundedRectangle (r, rad);
            g.setColour (Colours::white.withAlpha (0.12f));
            g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        }
    }
}

class WickLookAndFeel : public juce::LookAndFeel_V4
{
public:
    WickLookAndFeel()
    {
        setColour (juce::Slider::textBoxTextColourId, Theme::text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        using namespace juce;
        auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (8.0f);
        const float r = jmin (b.getWidth(), b.getHeight()) / 2.0f;
        const auto c = b.getCentre();
        const float ang = startAngle + pos * (endAngle - startAngle);

        Path track;  track.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, endAngle, true);
        g.setColour (Colour (0xff2a2540));
        g.strokePath (track, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));

        if (pos > 0.002f)
        {
            Path val;  val.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, ang, true);
            g.setColour (Theme::accent.withAlpha (0.30f));
            g.strokePath (val, PathStrokeType (12.0f, PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour (Theme::accent.brighter (0.25f));
            g.strokePath (val, PathStrokeType (4.5f, PathStrokeType::curved, PathStrokeType::rounded));
        }

        const float kr = r * 0.74f;
        g.setColour (Colours::black.withAlpha (0.55f));
        g.fillEllipse (c.x - kr, c.y - kr + 3.0f, kr * 2.0f, kr * 2.0f);
        g.setGradientFill (ColourGradient (Colour (0xff2e2b3c), c.x - kr * 0.4f, c.y - kr,
                                           Colour (0xff0c0b11), c.x + kr * 0.4f, c.y + kr, false));
        g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
        g.setColour (Colours::white.withAlpha (0.10f));
        g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.0f);

        Path p;  p.addRoundedRectangle (-1.5f, -kr + 5.0f, 3.0f, kr * 0.34f, 1.5f);
        g.setColour (Theme::text);
        g.fillPath (p, AffineTransform::rotation (ang).translated (c.x, c.y));
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hover, bool) override
    {
        using namespace juce;
        auto r = b.getLocalBounds().toFloat().reduced (3.0f);
        const bool on = b.getToggleState();
        Theme::drawPill (g, r, on);
        if (! on && hover)
        {
            g.setColour (Colours::white.withAlpha (0.05f));
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        }
        g.setColour (on ? Colours::white : Theme::dim);
        g.setFont (Theme::font (14.0f));
        g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hover, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (3.0f);
        Theme::drawPill (g, r, b.getComponentID() == "filled");
        if (hover || down)
        {
            g.setColour (juce::Colours::white.withAlpha (down ? 0.10f : 0.06f));
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        }
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setColour (juce::Colours::white);
        g.setFont (Theme::font (15.0f));
        g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
    }
};
