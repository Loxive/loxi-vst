// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Loxive
#include "PluginEditor.h"

void ScopeView::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(orange::panel); g.fillRect(r);
    orange::neonFrame(g, r.reduced(1.f), orange::accent, 10.f);

    auto plot = r.reduced(14.f); plot.removeFromRight(46.f);
    const float cx = plot.getCentreX(), cy = plot.getCentreY();
    g.setColour(orange::edge.withAlpha(0.6f));
    g.drawHorizontalLine((int) cy, plot.getX(), plot.getRight());
    g.drawVerticalLine((int) cx, plot.getY(), plot.getBottom());

    const int style = (int) proc.apvts.getRawParameterValue("style")->load();
    const float drive = juce::Decibels::decibelsToGain(proc.apvts.getRawParameterValue("drive")->load());
    juce::Path p;
    for (int i = 0; i <= 200; ++i)                // static transfer curve at the current drive
    {
        const float x = -1.f + 2.f * (float) i / 200.f;
        const float y = juce::jlimit(-1.2f, 1.2f, sat::f(style, x * drive));
        const float px = plot.getX() + (x * 0.5f + 0.5f) * plot.getWidth();
        const float py = cy - y / 1.2f * plot.getHeight() * 0.5f;
        i == 0 ? p.startNewSubPath(px, py) : p.lineTo(px, py);
    }
    g.setColour(orange::accent.withAlpha(0.25f)); g.strokePath(p, juce::PathStrokeType(6.f));
    g.setColour(orange::accent);                  g.strokePath(p, juce::PathStrokeType(2.f));
    g.setColour(orange::dim); g.setFont(orange::mono(11.f));
    g.drawText("TRANSFER", (int) plot.getX(), (int) r.getY() + 3, 120, 12, juce::Justification::left);

    // meters (peak, with fall-off)
    smIn  = juce::jmax(proc.meterIn.load(),  smIn * 0.9f);
    smOut = juce::jmax(proc.meterOut.load(), smOut * 0.9f);
    auto meter = [&](float x, float v, const char* label)
    {
        const float h = plot.getHeight();
        const float db = juce::jlimit(-60.f, 6.f, juce::Decibels::gainToDecibels(v, -60.f));
        const float fill = (db + 60.f) / 66.f * h;
        g.setColour(orange::edge); g.fillRect(x, plot.getY(), 10.f, h);
        g.setColour(db > 0.f ? orange::hot : orange::cyan);
        g.fillRect(x, plot.getBottom() - fill, 10.f, fill);
        g.setColour(orange::dim); g.drawText(label, (int) x - 6, (int) plot.getBottom() + 1, 22, 12, juce::Justification::centred);
    };
    meter(plot.getRight() + 8.f, smIn, "IN");
    meter(plot.getRight() + 26.f, smOut, "OUT");
}

LoxisatuEditor::LoxisatuEditor(LoxisatuProcessor& p) : AudioProcessorEditor(p), proc(p)
{
    setLookAndFeel(&laf);
    addAndMakeVisible(scope);
    addKnob(kIn,    "inGain",  "Input",  " dB");
    addKnob(kDrive, "drive",   "Drive",  " dB");
    addKnob(kHp,    "hpFreq",  "High-pass", " Hz");
    addKnob(kLp,    "lpFreq",  "Low-pass",  " Hz");
    addKnob(kLevel, "level",   "Level",  " dB");
    addKnob(kMix,   "mix",     "Mix",    " %");
    addKnob(kOut,   "outGain", "Output", " dB");

    style.addItemList(dynamic_cast<juce::AudioParameterChoice*>(proc.apvts.getParameter("style"))->choices, 1);
    osBox.addItemList(dynamic_cast<juce::AudioParameterChoice*>(proc.apvts.getParameter("os"))->choices, 1);
    slopeBox.addItemList(dynamic_cast<juce::AudioParameterChoice*>(proc.apvts.getParameter("filterSlope"))->choices, 1);
    addAndMakeVisible(style); addAndMakeVisible(osBox); addAndMakeVisible(autoGain);
    addAndMakeVisible(slopeBox); addAndMakeVisible(filterPre);
    aStyle = std::make_unique<CA>(proc.apvts, "style", style);
    aOs    = std::make_unique<CA>(proc.apvts, "os", osBox);
    aAuto  = std::make_unique<BA>(proc.apvts, "autoGain", autoGain);
    aSlope = std::make_unique<CA>(proc.apvts, "filterSlope", slopeBox);
    aPre   = std::make_unique<BA>(proc.apvts, "filterPre", filterPre);

    setResizable(true, true);
    setResizeLimits(560, 380, 1600, 1000);
    setSize(760, 460);
}

void LoxisatuEditor::addKnob(Knob& k, const char* id, const char* name, const char* suffix)
{
    k.s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 16);
    k.s.setTextValueSuffix(suffix);
    k.s.setDoubleClickReturnValue(true, proc.apvts.getParameter(id)->convertFrom0to1(proc.apvts.getParameter(id)->getDefaultValue()));
    k.l.setText(juce::String(name).toUpperCase(), juce::dontSendNotification);
    k.l.setJustificationType(juce::Justification::centred);
    k.l.setFont(orange::mono(11.f, true)); k.l.setColour(juce::Label::textColourId, orange::dim);
    addAndMakeVisible(k.s); addAndMakeVisible(k.l);
    k.a = std::make_unique<SA>(proc.apvts, id, k.s);
}

void LoxisatuEditor::paint(juce::Graphics& g)
{
    g.fillAll(orange::bg);
    g.setColour(orange::edge.withAlpha(0.10f));
    for (int x = 0; x < getWidth(); x += 40) g.drawVerticalLine(x, 0.f, (float) getHeight());
    for (int y = 0; y < getHeight(); y += 40) g.drawHorizontalLine(y, 0.f, (float) getWidth());
    g.setGradientFill(juce::ColourGradient(orange::accent.withAlpha(0.22f), 0.f, 0.f, juce::Colours::transparentBlack, 0.f, 90.f, false));
    g.fillRect(0, 0, getWidth(), 90);

    auto t = juce::Rectangle<int>(18, 8, 260, 30);
    g.setFont(orange::mono(24.f, true));
    g.setColour(orange::hot.withAlpha(0.35f)); g.drawText("LOXISATU", t.translated(2, 1), juce::Justification::left);
    g.setColour(orange::cyan.withAlpha(0.35f)); g.drawText("LOXISATU", t.translated(-1, 0), juce::Justification::left);
    g.setColour(juce::Colours::white);          g.drawText("LOXISATU", t, juce::Justification::left);
    g.setFont(orange::mono(10.f)); g.setColour(orange::dim);
    g.drawText("// SATURATION + DISTORTION  v" JucePlugin_VersionString, 20, 38, 280, 12, juce::Justification::left);
}

void LoxisatuEditor::paintOverChildren(juce::Graphics& g)
{
    g.setColour(juce::Colours::black.withAlpha(0.10f));       // CRT scanlines
    for (int y = 0; y < getHeight(); y += 3) g.drawHorizontalLine(y, 0.f, (float) getWidth());
}
void LoxisatuEditor::resized()
{
    auto r = getLocalBounds().reduced(16);
    r.removeFromTop(34);
    auto top = r.removeFromTop(28);
    style.setBounds(top.removeFromLeft(170)); top.removeFromLeft(8);
    osBox.setBounds(top.removeFromLeft(90));  top.removeFromLeft(8);
    autoGain.setBounds(top.removeFromLeft(110)); top.removeFromLeft(14);
    slopeBox.setBounds(top.removeFromLeft(110)); top.removeFromLeft(8);
    filterPre.setBounds(top.removeFromLeft(100));
    r.removeFromTop(10);

    auto knobs = r.removeFromBottom(juce::jmax(120, r.getHeight() / 3));
    const int w = knobs.getWidth() / 7;
    Knob* ks[] = { &kIn, &kDrive, &kHp, &kLp, &kLevel, &kMix, &kOut };
    for (auto* k : ks)
    {
        auto c = knobs.removeFromLeft(w);
        k->l.setBounds(c.removeFromTop(16)); k->s.setBounds(c);
    }
    scope.setBounds(r.reduced(0, 6));
}



