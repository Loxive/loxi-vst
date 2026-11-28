// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Loxive
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace cyber
{
const juce::Colour bg      { 0xff05030a };
const juce::Colour panel   { 0xff0b0714 };
const juce::Colour purple  { 0xffb026ff };   // main neon
const juce::Colour deep    { 0xff5a0fa0 };
const juce::Colour magenta { 0xffff2bd6 };
const juce::Colour cyan    { 0xff00f0ff };   // sparing accent
const juce::Colour text    { 0xffe9d5ff };
const juce::Colour dim     { 0xff8a6bb0 };

inline juce::Font mono(float h, bool bold = false)
{ return juce::Font(juce::FontOptions("Consolas", h, bold ? juce::Font::bold : juce::Font::plain)); }

// Neon frame with cut corners and a soft glow.
inline void neonFrame(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float cut = 8.f)
{
    juce::Path p;
    p.startNewSubPath(r.getX() + cut, r.getY());
    p.lineTo(r.getRight(), r.getY());
    p.lineTo(r.getRight(), r.getBottom() - cut);
    p.lineTo(r.getRight() - cut, r.getBottom());
    p.lineTo(r.getX(), r.getBottom());
    p.lineTo(r.getX(), r.getY() + cut);
    p.closeSubPath();
    g.setColour(c.withAlpha(0.18f)); g.strokePath(p, juce::PathStrokeType(4.f));
    g.setColour(c.withAlpha(0.9f));  g.strokePath(p, juce::PathStrokeType(1.2f));
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, bg);
        setColour(juce::Label::textColourId, text);
        setColour(juce::ComboBox::backgroundColourId, panel);
        setColour(juce::ComboBox::textColourId, text);
        setColour(juce::ComboBox::outlineColourId, deep);
        setColour(juce::ComboBox::arrowColourId, purple);
        setColour(juce::PopupMenu::backgroundColourId, panel);
        setColour(juce::PopupMenu::textColourId, text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, deep);
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour(juce::Slider::textBoxTextColourId, text);
        setColour(juce::Slider::textBoxBackgroundColourId, panel);
        setColour(juce::Slider::textBoxOutlineColourId, deep);
        setColour(juce::ScrollBar::thumbColourId, purple.withAlpha(0.7f));
        setColour(juce::ScrollBar::trackColourId, panel);
        setColour(juce::TextButton::buttonColourId, panel);
    }

    juce::Font getLabelFont(juce::Label& l) override { return mono(l.getFont().getHeight()); }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return mono(13.f); }
    juce::Font getPopupMenuFont() override { return mono(13.f); }

    void drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float>(0.f, 0.f, (float) w, (float) h).reduced(1.f);
        g.setColour(panel); g.fillRect(r);
        neonFrame(g, r, box.isMouseOver() ? magenta : purple, 5.f);
        juce::Path arrow;
        const float cx = (float) w - 14.f, cy = (float) h * 0.5f;
        arrow.addTriangle(cx - 4, cy - 2, cx + 4, cy - 2, cx, cy + 3);
        g.setColour(purple); g.fillPath(arrow);
    }

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        auto r = b.getLocalBounds().toFloat().reduced(1.f);
        const bool on = b.getToggleState();
        g.setColour(on ? magenta.withAlpha(0.28f) : panel); g.fillRect(r);
        neonFrame(g, r, on ? magenta : (over ? purple : deep), 5.f);
        g.setColour(on ? juce::Colours::white : text);
        g.setFont(mono(13.f, true));
        g.drawText(b.getButtonText().toUpperCase(), b.getLocalBounds(), juce::Justification::centred);
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                          juce::Slider::SliderStyle, juce::Slider& s) override
    {
        const float cy = (float) y + (float) h * 0.5f;
        g.setColour(deep.withAlpha(0.6f));
        g.fillRect((float) x, cy - 1.f, (float) w, 2.f);
        g.setColour(purple.withAlpha(0.25f)); g.fillRect((float) x, cy - 3.f, pos - (float) x, 6.f);
        g.setColour(purple);                  g.fillRect((float) x, cy - 1.f, pos - (float) x, 2.f);
        juce::Path d;                           // diamond thumb
        d.addQuadrilateral(pos, cy - 7, pos + 6, cy, pos, cy + 7, pos - 6, cy);
        g.setColour(magenta.withAlpha(0.3f)); g.strokePath(d, juce::PathStrokeType(4.f));
        g.setColour(s.isMouseOverOrDragging() ? juce::Colours::white : magenta); g.fillPath(d);
    }
};
} // namespace cyber

