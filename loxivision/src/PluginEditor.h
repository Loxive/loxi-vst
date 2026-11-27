#pragma once
#include "PluginProcessor.h"
#include "SpectrogramPanel.h"
#include "CyberLookAndFeel.h"

// Small neon icon button drawn in code (no image assets): padlock, freeze (pause bars) or settings gear.
class IconButton : public juce::Button
{
public:
    enum class Kind { Lock, Freeze, Gear, Bars };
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

// The whole interface: one edge-to-edge viewport (spectrogram + waveform) with a few icons floating inside it.
// Settings live in a panel that the gear opens; in a small window everything but the logo stays out of the way.
// It sits either in the host's editor window (docked) or in its own floating window (detached).
class Vst1View : public juce::Component
{
public:
    Vst1View(Vst1Processor&, std::function<void()> onToggleDetach);
    void setDetached(bool detached) { detachBtn.setButtonText(detached ? "Dock" : "Detach"); }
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
    static constexpr int kInnerH = 300;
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

class Vst1Editor : public juce::AudioProcessorEditor
{
public:
    explicit Vst1Editor(Vst1Processor&);
    ~Vst1Editor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void setDetached(bool shouldDetach);
    void requestToggle();

    cyber::LookAndFeel laf;
    Vst1Processor& proc;
    Vst1View view;
    std::unique_ptr<PopOutWindow> pop;
    juce::TextButton redock { "Dock back" };
    bool detached = false;
};





