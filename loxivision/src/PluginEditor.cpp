// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Loxive
#include "PluginEditor.h"

// ============================================================ view
Vst1View::Vst1View(Vst1Processor& p, std::function<void()> onToggleDetach) : proc(p)
{
    auto fill = [&](juce::ComboBox& c, const char* id)
    {
        auto* param = dynamic_cast<juce::AudioParameterChoice*>(proc.apvts.getParameter(id));
        c.addItemList(param->choices, 1);
        settingsInner.addAndMakeVisible(c);
    };
    fill(fftMode, "fftMode"); fill(colourMap, "colourMap"); fill(barsBox, "bars"); fill(anchorBox, "anchor");
    aFft    = std::make_unique<CA>(proc.apvts, "fftMode", fftMode);
    aCol    = std::make_unique<CA>(proc.apvts, "colourMap", colourMap);
    aBars   = std::make_unique<CA>(proc.apvts, "bars", barsBox);
    aAnchor = std::make_unique<CA>(proc.apvts, "anchor", anchorBox);
    fftMode.setTooltip("Analysis resolution: Transient = sharp in time, Harmonic = sharp in frequency");
    colourMap.setTooltip("Spectrogram colour map");
    barsBox.setTooltip("Length of the loop shown, in bars");
    anchorBox.setTooltip("Which bar the loop starts on");

    settingsInner.addAndMakeVisible(frameChk);
    frameChk.setTooltip("Replace the host window's title bar with our own thin bar and close button. Untick to get the host's bar back.");
    frameAttach = std::make_unique<juce::ParameterAttachment>(*proc.apvts.getParameter("ownFrame"),
        [this](float v) { frameChk.setToggleState(v > 0.5f, juce::dontSendNotification); if (onFrameToggle) onFrameToggle(v > 0.5f); });
    frameChk.setToggleState(proc.apvts.getRawParameterValue("ownFrame")->load() > 0.5f, juce::dontSendNotification);
    frameChk.onClick = [this] { frameAttach->setValueAsCompleteGesture(frameChk.getToggleState() ? 1.f : 0.f); };

    settingsInner.addAndMakeVisible(topChk);
    topChk.setTooltip("Keep this window above Ableton's other windows, so it stays visible when you click the playlist or other tracks.");
    topAttach = std::make_unique<juce::ParameterAttachment>(*proc.apvts.getParameter("alwaysOnTop"),
        [this](float v) { topChk.setToggleState(v > 0.5f, juce::dontSendNotification); if (onTopToggle) onTopToggle(v > 0.5f); });
    topChk.setToggleState(proc.apvts.getRawParameterValue("alwaysOnTop")->load() > 0.5f, juce::dontSendNotification);
    topChk.onClick = [this] { topAttach->setValueAsCompleteGesture(topChk.getToggleState() ? 1.f : 0.f); };

    settingsInner.addAndMakeVisible(detachBtn);
    detachBtn.onClick = std::move(onToggleDetach);
    detachBtn.setTooltip("Move this view into its own window, or back into the host window");

    auto setup = [&](juce::Slider& s, juce::Label& l, const char* text, const char* id, std::unique_ptr<SA>& a)
    {
        s.setSliderStyle(juce::Slider::LinearHorizontal);
        s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 54, 18);
        settingsInner.addAndMakeVisible(s);
        l.setText(juce::String(text).toUpperCase(), juce::dontSendNotification);
        l.setFont(cyber::mono(11.f, true)); l.setColour(juce::Label::textColourId, cyber::dim);
        settingsInner.addAndMakeVisible(l);
        a = std::make_unique<SA>(proc.apvts, id, s);
    };
    setup(floorDb, lFloor, "Floor dB", "floorDb", aFloor);
    setup(ceilDb,  lCeil,  "Ceil dB",  "ceilDb",  aCeil);
    setup(minHz,   lMin,   "Min Hz",   "minHz",   aMin);
    setup(maxHz,   lMax,   "Max Hz",   "maxHz",   aMax);
    setup(tilt,    lTilt,  "Bias",     "tilt",    aTilt);
    setup(bpm,     lBpm,   "BPM",      "bpm",     aBpm);

    settingsVp.setViewedComponent(&settingsInner, false);
    settingsVp.setScrollBarsShown(true, false);
    settingsCard.addAndMakeVisible(settingsVp);
    addChildComponent(settingsCard);

    addAndMakeVisible(spectro);
    addAndMakeVisible(titleBox);            // name + version, top centre (drag handle when the host title bar is gone)
    addChildComponent(closeBtn);            // our own close box, top right, shown only when the host title bar was removed
    closeBtn.setTooltip("Close");
    closeBtn.onClick = [this] { if (closeCb) closeCb(); };

    // overlay icons, on top of the viewport
    for (auto* b : { (juce::Button*) &lockBtn, (juce::Button*) &freezeBtn, (juce::Button*) &barsBtn, (juce::Button*) &gearBtn }) addAndMakeVisible(b);
    barsBtn.setTooltip("Loop length in bars: click to cycle 1, 2, 4, 8");
    barsAttach = std::make_unique<juce::ParameterAttachment>(*proc.apvts.getParameter("bars"),
        [this](float v) { barsBtn.setText(juce::String(1 << juce::jlimit(0, 3, (int) std::lround(v))) + "B"); });
    barsAttach->sendInitialUpdate();
    barsBtn.onClick = [this]
    {
        const int cur = (int) std::lround(proc.apvts.getRawParameterValue("bars")->load());
        barsAttach->setValueAsCompleteGesture((float) ((cur + 1) % 4));
    };
    lockBtn.setTooltip("Loop lock: on = data stays at its place in the bar loop, off = scrolling history");
    freezeBtn.setTooltip("Freeze: stop recording so you can inspect");
    gearBtn.setTooltip("Settings");

    for (auto* k : { &infoChk, &statusChk, &labelsChk }) addAndMakeVisible(k);
    labelsChk.setTooltip("Show the frequency scale, bar numbers and amplitude tag");
    aLabels = std::make_unique<BA>(proc.apvts, "showLabels", labelsChk);
    infoChk.setTooltip("Show the hover readout: frequency, note, position in the loop");
    statusChk.setTooltip("Show the status line: loop length, tempo, zoom");
    aInfo   = std::make_unique<BA>(proc.apvts, "showInfo", infoChk);
    aStatus = std::make_unique<BA>(proc.apvts, "showStatus", statusChk);

    freezeBtn.setClickingTogglesState(true);
    aFreeze = std::make_unique<BA>(proc.apvts, "freeze", freezeBtn);

    auto* display = proc.apvts.getParameter("display");               // choice: 0 = Loop (locked), 1 = Scroll
    lockAttach = std::make_unique<juce::ParameterAttachment>(*display,
        [this](float v) { lockBtn.setToggleState(v < 0.5f, juce::dontSendNotification); });
    lockAttach->sendInitialUpdate();
    lockBtn.onClick = [this] { lockAttach->setValueAsCompleteGesture(lockBtn.getToggleState() ? 1.f : 0.f); };

    gearBtn.setClickingTogglesState(true);
    gearBtn.onClick = [this]
    {
        settingsCard.setVisible(gearBtn.getToggleState());
        if (settingsCard.isVisible())           // above the viewport, with the icons still on top of the card
        {
            settingsCard.toFront(false);
            for (auto* b : { (juce::Component*) &lockBtn, (juce::Component*) &freezeBtn, (juce::Component*) &barsBtn, (juce::Component*) &gearBtn }) b->toFront(false);
        }
        layoutOverlay();
    };

    addMouseListener(this, true);           // hear the mouse over the children too, for the corner reveal
}

void Vst1View::paint(juce::Graphics& g) { g.fillAll(cyber::bg); }

void Vst1View::paintOverChildren(juce::Graphics& g)
{
    // subtle CRT scanlines from a cached image
    if (scanlines.isValid()) g.drawImageAt(scanlines, 0, 0);
}

void Vst1View::updateCornerHover(juce::Point<int> p)
{
    const bool now = juce::Rectangle<int>(0, getHeight() - 64, getWidth(), 64).contains(p);
    if (now != cornerHover) { cornerHover = now; layoutOverlay(); }
}
void Vst1View::mouseMove(const juce::MouseEvent& e) { updateCornerHover(e.getEventRelativeTo(this).getPosition()); }
void Vst1View::mouseExit(const juce::MouseEvent&)   { if (cornerHover) { cornerHover = false; layoutOverlay(); } }

void Vst1View::layoutOverlay()
{
    // In a small window the icons stay hidden until you hover the top-left corner (or the settings are open).
    const bool show = ! isCompact() || cornerHover || settingsCard.isVisible();
    // bottom right, just above the scrollbar that runs along the bottom edge
    const int by = getHeight() - 12 - 5 - 24, right = getWidth() - 8;
    gearBtn.setBounds(right - 24, by, 24, 24);
    barsBtn.setBounds(right - 24 - 4 - 34, by, 34, 24);
    freezeBtn.setBounds(right - 24 - 4 - 34 - 4 - 24, by, 24, 24);
    lockBtn.setBounds(right - 24 - 4 - 34 - 4 - 24 - 4 - 24, by, 24, 24);
    for (auto* b : { (juce::Component*) &lockBtn, (juce::Component*) &freezeBtn, (juce::Component*) &barsBtn, (juce::Component*) &gearBtn,
                     (juce::Component*) &infoChk, (juce::Component*) &statusChk, (juce::Component*) &labelsChk }) b->setVisible(show);
    // checkboxes sit bottom right, in a row to the left of the four icons
    const int clusterLeft = lockBtn.getX();
    labelsChk.setBounds(clusterLeft - 8 - 64, by + 3, 64, 18);
    statusChk.setBounds(labelsChk.getX() - 6 - 66, by + 3, 66, 18);
    infoChk.setBounds(statusChk.getX() - 6 - 52, by + 3, 52, 18);

    if (settingsCard.isVisible())
    {
        const int w = juce::jmin(380, getWidth() - 20), h = juce::jmin(kInnerH + 14, getHeight() - 12 - 5 - 24 - 6 - 40);
        settingsCard.setBounds(getWidth() - 8 - juce::jmax(60, w), by - 6 - juce::jmax(60, h), juce::jmax(60, w), juce::jmax(60, h));
        settingsVp.setBounds(settingsCard.getLocalBounds().reduced(6));
        const int iw = settingsVp.getWidth() - (kInnerH > settingsVp.getHeight() ? settingsVp.getScrollBarThickness() : 0);
        settingsInner.setSize(juce::jmax(180, iw), kInnerH);

        auto r = settingsInner.getLocalBounds().reduced(2);
        auto row = r.removeFromTop(28);
        fftMode.setBounds(row.removeFromLeft(row.getWidth() / 2 - 3)); row.removeFromLeft(6); colourMap.setBounds(row);
        r.removeFromTop(6);
        row = r.removeFromTop(28);
        barsBox.setBounds(row.removeFromLeft(row.getWidth() / 2 - 3)); row.removeFromLeft(6); anchorBox.setBounds(row);
        r.removeFromTop(10);
        juce::Slider* ss[] = { &floorDb, &ceilDb, &minHz, &maxHz, &tilt, &bpm };
        juce::Label* ls[]  = { &lFloor, &lCeil, &lMin, &lMax, &lTilt, &lBpm };
        for (int i = 0; i < 6; ++i)
        {
            auto cell = r.removeFromTop(26);
            ls[i]->setBounds(cell.removeFromLeft(62)); ss[i]->setBounds(cell.reduced(2, 0));
        }
        r.removeFromTop(8);
        frameChk.setBounds(r.removeFromTop(22));
        r.removeFromTop(4);
        topChk.setBounds(r.removeFromTop(22));
        r.removeFromTop(8);
        detachBtn.setBounds(r.removeFromTop(28));
    }
}

void Vst1View::resized()
{
    if (getWidth() > 0 && getHeight() > 0 && (scanlines.getWidth() != getWidth() || scanlines.getHeight() != getHeight()))
    {
        scanlines = juce::Image(juce::Image::ARGB, getWidth(), getHeight(), true);
        juce::Graphics sg(scanlines);
        sg.setColour(juce::Colours::black.withAlpha(0.10f));
        for (int y = 0; y < getHeight(); y += 3) sg.drawHorizontalLine(y, 0.f, (float) getWidth());
    }
    spectro.setBounds(getLocalBounds());                  // the viewport gets everything, edge to edge
    titleBox.setBounds((getWidth() - 248) / 2, 5, 248, 22);    // top centre, floating over the viewport
    closeBtn.setBounds(getWidth() - 34, 5, 28, 22);            // top right
    layoutOverlay();
}
// ============================================================ editor (the host's window)
Vst1Editor::Vst1Editor(Vst1Processor& p)
    : AudioProcessorEditor(p), proc(p), view(p, [this] { requestToggle(); })
{
    setLookAndFeel(&laf);
    view.setLookAndFeel(&laf);
    redock.onClick = [this] { requestToggle(); };
    view.onFrameToggle = [this](bool on) { if (! detached) applyFrame(on); };
    view.onTopToggle   = [this](bool on) { if (! detached) applyTopmost(on); };
    addChildComponent(redock);

    setResizable(true, true);
    setResizeLimits(300, 120, 4000, 2400);
    setDetached((bool) proc.apvts.state.getProperty("detachedPref", false));    // docked by default: one window, the host's own
    startTimer(250);                                                            // then swap the host title bar for ours
}

void Vst1Editor::timerCallback()
{
    if (detached) return;
    auto* peer = getPeer();
    if (peer == nullptr) return;                                    // window not on screen yet
    const bool onTop = proc.apvts.getRawParameterValue("alwaysOnTop")->load() > 0.5f;
    if (! frameDone)                                                // once: swap the title bar, apply always-on-top
    {
        frameDone = true;
        applyFrame(proc.apvts.getRawParameterValue("ownFrame")->load() > 0.5f);
        applyTopmost(onTop);
    }
    // keep following the host: hide when its main window is minimised, come back when it is restored
    hostframe::followHostMinimize(peer->getNativeHandle(), hiddenByHost, onTop);
}
void Vst1Editor::applyTopmost(bool on)
{
    if (auto* peer = getPeer()) { hostframe::setTopmost(peer->getNativeHandle(), on); topmostSet = on; }
}

void Vst1Editor::applyFrame(bool want)
{
    if (want && ! frame.stripped)
    {
        if (auto* peer = getPeer())
            if (hostframe::strip(peer->getNativeHandle(), frame))
                view.setFramed(true, [this] { hostframe::requestClose(frame); }, [this] { hostframe::startDrag(frame); });
    }
    else if (! want && frame.stripped)
    {
        hostframe::restore(frame);
        view.setFramed(false, {}, {});
    }
    resized();
}

Vst1Editor::~Vst1Editor()
{
    stopTimer();
    if (hiddenByHost) if (auto* peer = getPeer()) { bool h = hiddenByHost; hostframe::followHostMinimize(peer->getNativeHandle(), h, false); }   // never leave it hidden
    if (topmostSet) if (auto* peer = getPeer()) hostframe::setTopmost(peer->getNativeHandle(), false);   // hand the window back as it was
    hostframe::restore(frame);              // give the host its title bar back
    if (pop != nullptr) { pop->clearContentComponent(); pop.reset(); }
    view.setLookAndFeel(nullptr);
    setLookAndFeel(nullptr);
}

void Vst1Editor::requestToggle()
{
    // Defer: the click that triggers this lives inside the component we are about to move or destroy.
    juce::MessageManager::callAsync([safe = juce::Component::SafePointer<Vst1Editor>(this)]
    {
        if (safe != nullptr) safe->setDetached(! safe->detached);
    });
}

void Vst1Editor::setDetached(bool shouldDetach)
{
    detached = shouldDetach;
    proc.apvts.state.setProperty("detachedPref", shouldDetach, nullptr);       // new key: old projects that saved "detached" do not bring the mini window back
    view.setDetached(shouldDetach);

    if (shouldDetach)
    {
        removeChildComponent(&view);
        pop = std::make_unique<PopOutWindow>(
            [safe = juce::Component::SafePointer<Vst1Editor>(this)]
            { juce::MessageManager::callAsync([safe] { if (safe != nullptr) safe->setDetached(false); }); },
            [this](juce::Rectangle<int> b) { proc.apvts.state.setProperty("popBounds", b.toString(), nullptr); });
        pop->setContentNonOwned(&view, false);

        // Where it was last time, if that spot is still on a screen; otherwise centred on the main display.
        const auto displays = juce::Desktop::getInstance().getDisplays();
        auto b = juce::Rectangle<int>::fromString(proc.apvts.state.getProperty("popBounds", "").toString());
        if (b.isEmpty() || ! displays.getTotalBounds(true).contains(b.getCentre()))
        {
            const auto area = displays.getPrimaryDisplay()->userArea.reduced(40);
            b = juce::Rectangle<int>(juce::jmin(1200, area.getWidth()), juce::jmin(700, area.getHeight())).withCentre(area.getCentre());
        }
        pop->setBounds(b);
        pop->setVisible(true);

        redock.setVisible(true);
        setSize(460, 150);
    }
    else
    {
        if (pop != nullptr) { pop->clearContentComponent(); pop.reset(); }
        addAndMakeVisible(view);
        redock.setVisible(false);
        setSize((int) proc.apvts.state.getProperty("dockW", 1200), (int) proc.apvts.state.getProperty("dockH", 750));
        view.setBounds(getLocalBounds());
        view.repaint();
    }
    repaint();
}

void Vst1Editor::paint(juce::Graphics& g)
{
    g.fillAll(cyber::bg);
    if (! detached) return;
    g.setColour(cyber::deep.withAlpha(0.14f));
    for (int x = 0; x < getWidth(); x += 40) g.drawVerticalLine(x, 0.f, (float) getHeight());
    g.setFont(cyber::mono(18.f, true)); g.setColour(juce::Colours::white);
    g.drawText("LOXIVISION", getLocalBounds().removeFromTop(60), juce::Justification::centred);
    g.setFont(cyber::mono(11.f)); g.setColour(cyber::dim);
    g.drawText("// open in its own window", getLocalBounds().withTrimmedTop(46).removeFromTop(20), juce::Justification::centred);
    cyber::neonFrame(g, getLocalBounds().toFloat().reduced(3.f), cyber::purple, 10.f);
}

void Vst1Editor::resized()
{
    if (detached)
    {
        redock.setBounds(getLocalBounds().withSizeKeepingCentre(140, 28).translated(0, 34));
        return;
    }
    view.setBounds(getLocalBounds());
    if (getWidth() > 200 && getHeight() > 120)      // remember the docked size
    {
        proc.apvts.state.setProperty("dockW", getWidth(), nullptr);
        proc.apvts.state.setProperty("dockH", getHeight(), nullptr);
    }
}









































