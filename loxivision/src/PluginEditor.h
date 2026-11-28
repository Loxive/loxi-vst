// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Loxive
#pragma once
#include "PluginProcessor.h"
#include "SpectrogramPanel.h"
#include "CyberLookAndFeel.h"
#include "HostFrame.h"

// Small neon icon button drawn in code (no image assets): padlock, freeze (pause bars) or settings gear.
class IconButton : public juce::Button
{
public:
    enum class Kind { Lock, Freeze, Gear, Bars, Close };
    explicit IconButton(Kind k) : juce::Button({}), kind(k) {}
    void setText(const juce::String& s) { text = s; repaint(); }

    void paintButton(juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced(1.5f);
        const bool on = getToggleState();
        const juce::Colour c = kind == Kind::Freeze ? (on ? cyber::cyan : cyber::purple) : (on ? cyber::magenta : cyber::purple);
        g.setColour(cyber::bg.withAlpha(down ? 0.92f : 0.72f)); g.fillRect(r);
        cyber::neonFrame(g, r, over ? c.brighter(0.3f) : c, 4.f);
        g.setColour(over || on ? juce::Colours::white : cyber::text.withAlpha(0.85f));
        const float cx = r.getCentreX(), cy = r.getCentreY(), pi = juce::MathConstants<float>::pi;
        if (kind == Kind::Lock)             // closed shackle = locked to the loop, raised shackle = free scrolling
        {
            g.fillRoundedRectangle(cx - 5.f, cy - 1.f, 10.f, 8.f, 1.5f);
            juce::Path sh;
            sh.startNewSubPath(cx - 3.5f, cy - 1.f); sh.lineTo(cx - 3.5f, cy - 3.f);
            sh.addCentredArc(cx, cy - 3.f, 3.5f, 3.5f, 0.f, -pi * 0.5f, pi * 0.5f, false);
            sh.lineTo(cx + 3.5f, cy - 1.f);
            if (! on) sh.applyTransform(juce::AffineTransform::translation(0.f, -3.f));
            g.strokePath(sh, juce::PathStrokeType(1.6f));
        }
        else if (kind == Kind::Freeze)
        {
            g.fillRect(cx - 4.5f, cy - 5.f, 3.f, 10.f);
            g.fillRect(cx + 1.5f, cy - 5.f, 3.f, 10.f);
        }
        else if (kind == Kind::Close)
        {
            g.setColour(over ? cyber::magenta : juce::Colours::white);
            g.drawLine(cx - 4.5f, cy - 4.5f, cx + 4.5f, cy + 4.5f, 1.8f);
            g.drawLine(cx - 4.5f, cy + 4.5f, cx + 4.5f, cy - 4.5f, 1.8f);
        }
        else if (kind == Kind::Bars)
        {
            g.setFont(cyber::mono(12.f, true));
            g.drawText(text, getLocalBounds(), juce::Justification::centred);
        }
        else
        {
            g.drawEllipse(cx - 3.2f, cy - 3.2f, 6.4f, 6.4f, 1.6f);
            for (int i = 0; i < 8; ++i)
            {
                const float a = (float) i * pi / 4.f;
                g.drawLine(cx + std::sin(a) * 4.6f, cy - std::cos(a) * 4.6f, cx + std::sin(a) * 6.6f, cy - std::cos(a) * 6.6f, 2.f);
            }
        }
    }

private:
    Kind kind;
    juce::String text;
};

// Small neon checkbox: a square with a tick, and a label.
class NeonCheck : public juce::ToggleButton
{
public:
    using juce::ToggleButton::ToggleButton;
    void paintButton(juce::Graphics& g, bool over, bool) override
    {
        const auto r = getLocalBounds().toFloat();
        const juce::Rectangle<float> box(1.5f, (r.getHeight() - 14.f) * 0.5f, 14.f, 14.f);
        const bool on = getToggleState();
        g.setColour(cyber::bg.withAlpha(0.75f)); g.fillRect(box);
        cyber::neonFrame(g, box, on ? cyber::cyan : cyber::purple, 3.f);
        if (on)
        {
            juce::Path tick;
            tick.startNewSubPath(box.getX() + 3.f, box.getCentreY());
            tick.lineTo(box.getCentreX() - 0.5f, box.getBottom() - 3.5f);
            tick.lineTo(box.getRight() - 3.f, box.getY() + 3.5f);
            g.setColour(cyber::cyan); g.strokePath(tick, juce::PathStrokeType(1.8f));
        }
        g.setColour(over || on ? juce::Colours::white : cyber::text.withAlpha(0.85f));
        g.setFont(cyber::mono(11.f, true));
        g.drawText(getButtonText(), r.withTrimmedLeft(box.getRight() + 6.f).toNearestInt(), juce::Justification::centredLeft);
    }
};

// The whole interface: one edge-to-edge viewport (spectrogram + waveform) with a few icons floating inside it.
// Settings live in a panel that the gear opens; in a small window everything but the logo stays out of the way.
// It sits either in the host's editor window (docked) or in its own floating window (detached).
class Vst1View : public juce::Component
{
public:
    Vst1View(Vst1Processor&, std::function<void()> onToggleDetach);
    std::function<void(bool)> onFrameToggle;          // the "Own title bar" checkbox in the settings panel
    std::function<void(bool)> onTopToggle;            // the "Always on top" checkbox
    void setDetached(bool detached) { detachBtn.setButtonText(detached ? "Dock" : "Detach"); }
    // The name box at the top is always shown. When the host window's own title bar has been removed, it also
    // becomes the drag handle, and a close box appears at the top right.
    void setFramed(bool framed, std::function<void()> onClose, std::function<void()> onDrag)
    {
        closeCb = std::move(onClose); titleBox.onDrag = std::move(onDrag);
        titleBox.draggable = framed; closeBtn.setVisible(framed); framedBar = framed; resized(); repaint();
    }
    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;

private:
    struct Card : juce::Component           // backing for the settings panel
    {
        void paint(juce::Graphics& g) override
        {
            g.setColour(cyber::panel.withAlpha(0.95f)); g.fillRect(getLocalBounds());
            cyber::neonFrame(g, getLocalBounds().toFloat().reduced(1.5f), cyber::purple, 8.f);
        }
    };

    struct TitleBox : juce::Component        // name, "by loxive" and version in a neon box, top centre
    {
        std::function<void()> onDrag;
        bool draggable = false;
        void paint(juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat().reduced(1.5f);
            g.setColour(cyber::bg.withAlpha(0.80f)); g.fillRect(r);
            cyber::neonFrame(g, r, cyber::purple, 5.f);
            const auto t = getLocalBounds().withTrimmedLeft(12).withTrimmedRight(10);

            const juce::Font nameFont = cyber::mono(13.f, true);
            g.setFont(nameFont);
            g.setColour(cyber::magenta.withAlpha(0.35f)); g.drawText("LOXIVISION", t.translated(1, 1), juce::Justification::centredLeft);
            g.setColour(cyber::cyan.withAlpha(0.30f));    g.drawText("LOXIVISION", t.translated(-1, 0), juce::Justification::centredLeft);
            g.setColour(juce::Colours::white);            g.drawText("LOXIVISION", t, juce::Justification::centredLeft);

            // "by loxive": thin face with a neon glow (soft halo passes first, crisp text on top)
            juce::GlyphArrangement ga; ga.addLineOfText(nameFont, "LOXIVISION", 0.f, 0.f);
            const int nameW = (int) std::ceil(ga.getBoundingBox(0, -1, true).getWidth());
            const juce::Font thin(juce::FontOptions("Segoe UI Light", 11.5f, juce::Font::plain));
            const auto by = t.withTrimmedLeft(nameW + 7);
            g.setFont(thin);
            for (int dx = -2; dx <= 2; ++dx)
                for (int dy = -2; dy <= 2; ++dy)
                    if (dx != 0 || dy != 0) { g.setColour(cyber::purple.withAlpha(0.10f)); g.drawText("by loxive", by.translated(dx, dy), juce::Justification::centredLeft); }
            g.setColour(cyber::magenta.withAlpha(0.35f)); g.drawText("by loxive", by.translated(1, 0), juce::Justification::centredLeft);
            g.setColour(cyber::text);                     g.drawText("by loxive", by, juce::Justification::centredLeft);

            g.setFont(cyber::mono(10.f)); g.setColour(cyber::dim);
            g.drawText("v" JucePlugin_VersionString, t, juce::Justification::centredRight);
        }
        void mouseDown(const juce::MouseEvent&) override { if (draggable && onDrag) onDrag(); }   // drag the window by this box
    };

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void layoutOverlay();
    void updateCornerHover(juce::Point<int> p);
    bool isCompact() const { return getWidth() < 480 || getHeight() < 220; }

    Vst1Processor& proc;
    SpectrogramPanel spectro { proc };

    IconButton lockBtn { IconButton::Kind::Lock }, freezeBtn { IconButton::Kind::Freeze }, gearBtn { IconButton::Kind::Gear },
               barsBtn { IconButton::Kind::Bars };
    std::unique_ptr<juce::ParameterAttachment> lockAttach, barsAttach;
    NeonCheck infoChk { "Info" }, statusChk { "Status" }, labelsChk { "Labels" };   // bottom right: hover readout, status line, scale labels
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> aInfo, aStatus, aLabels;

    TitleBox titleBox;
    IconButton closeBtn { IconButton::Kind::Close };
    std::function<void()> closeCb;
    bool framedBar = false;
    NeonCheck frameChk { "Own title bar" }, topChk { "Always on top" };
    std::unique_ptr<juce::ParameterAttachment> frameAttach, topAttach;
    Card settingsCard;
    juce::Viewport settingsVp;
    juce::Component settingsInner;
    juce::ComboBox fftMode, colourMap, barsBox, anchorBox;
    juce::TextButton detachBtn { "Dock" };
    juce::Slider floorDb, ceilDb, minHz, maxHz, tilt, bpm;
    juce::Label lFloor, lCeil, lMin, lMax, lTilt, lBpm;
    std::unique_ptr<CA> aFft, aCol, aBars, aAnchor;
    std::unique_ptr<BA> aFreeze;
    std::unique_ptr<SA> aFloor, aCeil, aMin, aMax, aTilt, aBpm;

    juce::TooltipWindow tooltips { this, 450 };
    juce::Image scanlines;                  // pre-rendered CRT overlay (rebuilt on resize)
    bool cornerHover = false;
    static constexpr int kInnerH = 364;
};

// Floating window that holds the view when it is detached. Remembers where it was.
class PopOutWindow : public juce::DocumentWindow
{
public:
    PopOutWindow(std::function<void()> onCloseRequested, std::function<void(juce::Rectangle<int>)> onBoundsChanged)
        : juce::DocumentWindow("loxivision", cyber::bg, juce::DocumentWindow::allButtons),
          closeCb(std::move(onCloseRequested)), boundsCb(std::move(onBoundsChanged))
    {
        setUsingNativeTitleBar(true);
        setResizable(true, true);
        setResizeLimits(260, 120, 4000, 2400);
        setAlwaysOnTop(true);                       // stay above the DAW, like a plugin window should
    }
    void closeButtonPressed() override { if (closeCb) closeCb(); }
    void moved() override   { juce::DocumentWindow::moved();   report(); }
    void resized() override { juce::DocumentWindow::resized(); report(); }

private:
    void report() { if (boundsCb && isShowing()) boundsCb(getBounds()); }
    std::function<void()> closeCb;
    std::function<void(juce::Rectangle<int>)> boundsCb;
};

class Vst1Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Vst1Editor(Vst1Processor&);
    ~Vst1Editor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void setDetached(bool shouldDetach);
    void requestToggle();
    void timerCallback() override;        // once the window exists: try to swap its title bar for ours
    void applyFrame(bool want);
    void applyTopmost(bool on);
    bool topmostSet = false;

    hostframe::State frame;
    bool frameDone = false, hiddenByHost = false;

    cyber::LookAndFeel laf;
    Vst1Processor& proc;
    Vst1View view;
    std::unique_ptr<PopOutWindow> pop;
    juce::TextButton redock { "Dock back" };
    bool detached = false;
};































