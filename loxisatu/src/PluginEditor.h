// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Loxive
#pragma once
#include "PluginProcessor.h"

namespace orange
{
const juce::Colour bg     { 0xff05030a };
const juce::Colour panel  { 0xff0b0714 };
const juce::Colour edge   { 0xff5a0fa0 };
const juce::Colour accent { 0xffb026ff };
const juce::Colour hot    { 0xffff2bd6 };
const juce::Colour cyan   { 0xff00f0ff };
const juce::Colour text   { 0xffe9d5ff };
const juce::Colour dim    { 0xff8a6bb0 };

inline juce::Font mono(float h, bool bold = false)
{ return juce::Font(juce::FontOptions("Consolas", h, bold ? juce::Font::bold : juce::Font::plain)); }

inline void neonFrame(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float cut = 8.f)
{
    juce::Path p;
    p.startNewSubPath(r.getX() + cut, r.getY()); p.lineTo(r.getRight(), r.getY());
    p.lineTo(r.getRight(), r.getBottom() - cut); p.lineTo(r.getRight() - cut, r.getBottom());
    p.lineTo(r.getX(), r.getBottom());           p.lineTo(r.getX(), r.getY() + cut);
    p.closeSubPath();
    g.setColour(c.withAlpha(0.18f)); g.strokePath(p, juce::PathStrokeType(4.f));
    g.setColour(c.withAlpha(0.9f));  g.strokePath(p, juce::PathStrokeType(1.2f));
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        setColour(juce::ComboBox::backgroundColourId, panel);
        setColour(juce::ComboBox::textColourId, text);
        setColour(juce::ComboBox::outlineColourId, edge);
        setColour(juce::ComboBox::arrowColourId, accent);
        setColour(juce::PopupMenu::backgroundColourId, panel);
        setColour(juce::PopupMenu::textColourId, text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, accent.darker(0.4f));
        setColour(juce::Label::textColourId, text);
        setColour(juce::Slider::textBoxTextColourId, text);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    }
    juce::Font getLabelFont(juce::Label& l) override { return mono(l.getFont().getHeight()); }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return mono(13.f); }
    juce::Font getPopupMenuFont() override { return mono(13.f); }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        const auto r = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(6.f);
        const float rad = juce::jmin(r.getWidth(), r.getHeight()) * 0.5f, cx = r.getCentreX(), cy = r.getCentreY();
        const float ang = a0 + pos * (a1 - a0);
        juce::Path track; track.addCentredArc(cx, cy, rad, rad, 0.f, a0, a1, true);
        g.setColour(edge); g.strokePath(track, juce::PathStrokeType(4.f));
        juce::Path val; val.addCentredArc(cx, cy, rad, rad, 0.f, a0, ang, true);
        g.setColour(accent.withAlpha(0.25f)); g.strokePath(val, juce::PathStrokeType(9.f));
        g.setColour(s.isMouseOverOrDragging() ? hot : accent); g.strokePath(val, juce::PathStrokeType(4.f));
        g.setColour(panel); g.fillEllipse(cx - rad * 0.68f, cy - rad * 0.68f, rad * 1.36f, rad * 1.36f);
        const float ix = cx + std::sin(ang) * rad * 0.62f, iy = cy - std::cos(ang) * rad * 0.62f;
        g.setColour(text); g.drawLine(cx + std::sin(ang) * rad * 0.28f, cy - std::cos(ang) * rad * 0.28f, ix, iy, 2.f);
    }
    void drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float>(0.f, 0.f, (float) w, (float) h).reduced(1.f);
        g.setColour(panel); g.fillRect(r);
        neonFrame(g, r, box.isMouseOver() ? hot : accent, 5.f);
        juce::Path a; const float cx = (float) w - 14.f, cy = (float) h * 0.5f;
        a.addTriangle(cx - 4, cy - 2, cx + 4, cy - 2, cx, cy + 3);
        g.setColour(accent); g.fillPath(a);
    }
    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        auto r = b.getLocalBounds().toFloat().reduced(1.f);
        const bool on = b.getToggleState();
        g.setColour(on ? hot.withAlpha(0.28f) : panel); g.fillRect(r);
        neonFrame(g, r, on ? hot : (over ? accent : edge), 5.f);
        g.setColour(on ? juce::Colours::white : text); g.setFont(mono(12.f, true));
        g.drawText(b.getButtonText().toUpperCase(), b.getLocalBounds(), juce::Justification::centred);
    }
};
} // namespace orange

// Transfer-curve display + in/out meters.
class ScopeView : public juce::Component, private juce::Timer
{
public:
    explicit ScopeView(LoxisatuProcessor& p) : proc(p) { startTimerHz(30); }
    void paint(juce::Graphics& g) override;
private:
    void timerCallback() override { repaint(); }
    LoxisatuProcessor& proc;
    float smIn = 0.f, smOut = 0.f;
};

class LoxisatuEditor : public juce::AudioProcessorEditor
{
public:
    explicit LoxisatuEditor(LoxisatuProcessor&);
    ~LoxisatuEditor() override { setLookAndFeel(nullptr); }
    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider s; juce::Label l; std::unique_ptr<SA> a;
    };

    void addKnob(Knob& k, const char* id, const char* name, const char* suffix);

    orange::LookAndFeel laf;
    LoxisatuProcessor& proc;
    ScopeView scope { proc };
    Knob kIn, kDrive, kHp, kLp, kLevel, kMix, kOut;
    juce::ComboBox style, osBox, slopeBox;
    juce::ToggleButton autoGain { "Auto gain" }, filterPre { "Filter pre" };
    std::unique_ptr<CA> aStyle, aOs, aSlope;
    std::unique_ptr<BA> aAuto, aPre;
};


