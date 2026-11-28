// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Loxive
#pragma once
#include "PluginProcessor.h"
#include "CyberLookAndFeel.h"

// Spectrogram + true-waveform strip sharing one zoomable / scrollable time axis.
//  - History: last kCols columns (~87 s at 48 kHz) are kept.
//  - Wheel or drag: scroll horizontally (leaves live mode). Ctrl+wheel: zoom time. Alt+wheel on waveform: zoom amplitude.
//  - Scrollbar: scrub through history. Double-click: back to live. Drag the bar between the views to resize.
//  - Live modes: Sweep (playhead overwrites left->right) or Scroll (newest at right).
class SpectrogramPanel : public juce::Component, private juce::Timer, private juce::ScrollBar::Listener
{
public:
    static constexpr int kCols = 4096;
    static constexpr int kCoarse = 32;                         // coarse waveform level: slices per column, for wide views
    static constexpr int16_t kEmptyMin = 32767, kEmptyMax = -32768;
    static int16_t toI16(float v) { return (int16_t) juce::roundToInt(juce::jlimit(-1.f, 1.f, v) * 32767.f); }

    explicit SpectrogramPanel(Vst1Processor& p)
        : proc(p), image(juce::Image::RGB, kCols, prism::kBands, true),
          wsMin((size_t) kCols * prism::kSub, kEmptyMin), wsMax((size_t) kCols * prism::kSub, kEmptyMax),   // sentinel = nothing recorded yet
          wcMin((size_t) kCols * kCoarse, kEmptyMin), wcMax((size_t) kCols * kCoarse, kEmptyMax),
          bar(false)
    {
        batch.reserve((size_t) prism::ColumnFifo::kSize);
        image.clear(image.getBounds(), juce::Colours::black);
        split = (float) (double) proc.apvts.state.getProperty("split", 0.7);
        zoom = juce::jlimit(1.f, 2048.f, (float) (double) proc.apvts.state.getProperty("zoom", 1.0));
        ampZoom = juce::jlimit(1.f, 64.f, (float) (double) proc.apvts.state.getProperty("ampZoom", 1.0));
        updateTimebase();                                                   // work out the loop length before restoring the scroll spot
        loopView = (int) proc.apvts.state.getProperty("loopView", 0); clampLoopView();
        addAndMakeVisible(bar);
        bar.addListener(this);
        bar.setAutoHide(false);
        startTimerHz(30);
    }
    ~SpectrogramPanel() override { bar.removeListener(this); }

    void resized() override { bar.setBounds(getLocalBounds().removeFromBottom(12)); }   // flush with the bottom edge of the window

    void paint(juce::Graphics& g) override
    {
        g.fillAll(cyber::bg);
        {
            juce::Path outline;                                      // same cut-corner shape as the neon frame
            const auto b = getLocalBounds().toFloat().reduced(0.5f);
            constexpr float cut = 8.f;
            outline.startNewSubPath(b.getX() + cut, b.getY());          outline.lineTo(b.getRight(), b.getY());
            outline.lineTo(b.getRight(), b.getBottom() - cut);          outline.lineTo(b.getRight() - cut, b.getBottom());
            outline.lineTo(b.getX(), b.getBottom());                    outline.lineTo(b.getX(), b.getY() + cut);
            outline.closeSubPath();
            g.reduceClipRegion(outline);
        }
        auto area = getLocalBounds().withTrimmedBottom(12);
        auto [specR, splitR, waveR] = layoutRects(area);
        g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);   // nearest-neighbour: far cheaper, plenty for a spectrogram

        const float lo = pv("minHz");
        const float hi = juce::jmax(lo * 1.5f, pv("maxHz"));
        const float span = std::log(prism::kMaxHz / prism::kMinHz);
        const int bLo = juce::jlimit(0, prism::kBands - 2, (int) (std::log(lo / prism::kMinHz) / span * prism::kBands));
        const int bHi = juce::jlimit(bLo + 1, prism::kBands, (int) (std::log(hi / prism::kMinHz) / span * prism::kBands));
        const int srcY = prism::kBands - bHi, srcH = bHi - bLo;

        const int64_t tail = juce::jmax<int64_t>(0, total - kCols);
        const bool loop = loopMode();
        const int64_t w0 = loop ? (int64_t) loopView : windowStart();

        const bool hasSpec = ! specR.isEmpty();
        const int topY = hasSpec ? specR.getY() : waveR.getY();

        // ---- spectrogram columns ----
        if (! hasSpec) {}
        else if (loop)       // loop-locked: column i always shows the same spot in the bar loop
            g.drawImage(image, specR.getX(), specR.getY(), specR.getWidth(), specR.getHeight(),
                        (int) loopView, srcY, spanCols, srcH);
        else
        {
            const int64_t a = juce::jmax(w0, tail), b = juce::jmin(w0 + spanCols, total);
            if (b > a) drawRun(g, specR, a, b - a, a, w0, srcY, srcH);
        }

        // frequency grid
        g.setFont(cyber::mono(11.f));
        for (float f : { 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f })
        {
            if (! hasSpec || f < lo || f > hi) continue;
            const float y = (float) specR.getBottom() - (float) specR.getHeight() * std::log(f / lo) / std::log(hi / lo);
            g.setColour(cyber::purple.withAlpha(0.30f));
            g.drawHorizontalLine((int) y, (float) specR.getX(), (float) specR.getRight());
            if (pv("showLabels") < 0.5f) continue;                 // the grid line stays, its text goes
            g.setColour(cyber::text.withAlpha(0.8f));
            g.drawText(f >= 1000 ? juce::String(f / 1000, 0) + "k" : juce::String((int) f),
                       specR.getX() + 3, (int) y - 12, 40, 12, juce::Justification::left);
        }

        // ---- splitter handle ----
        g.setColour(splitHover ? cyber::magenta : cyber::deep);
        g.fillRect(split <= 0.f || split >= 1.f ? splitR.reduced(16, 0) : splitR);

        // ---- true waveform: sample-accurate min/max, a coarser level for wide views, a real line when zoomed in ----
        g.setColour(cyber::panel); g.fillRect(waveR);
        const float mid = (float) waveR.getCentreY(), amp = (float) waveR.getHeight() * 0.5f * ampZoom;
        g.setColour(cyber::magenta);
        const int W = waveR.isEmpty() ? 0 : waveR.getWidth();
        if (W > 0)
        {
            const double subsPerPx = (double) spanCols * prism::kSub / W;       // samples per pixel
            const bool coarse = subsPerPx >= (double) (prism::kSub / kCoarse);   // wide view: use the 32-slice level
            const int perCol = coarse ? kCoarse : prism::kSub;
            const auto& mnA = coarse ? wcMin : wsMin;
            const auto& mxA = coarse ? wcMax : wsMax;

            auto sliceAt = [&](int64_t s, float& outLo, float& outHi) -> bool
            {
                size_t k;
                if (loop)
                {
                    if (s < 0 || s >= (int64_t) loopCols * perCol) return false;
                    k = (size_t) s;                                              // slice index inside the loop
                }
                else
                {
                    const int64_t colIdx = floorDiv(s, perCol);
                    const int64_t col = srcOf(colIdx);
                    if (col < 0) return false;
                    k = (size_t) ((col % kCols) * perCol + (s - colIdx * perCol));
                }
                if (mnA[k] > mxA[k]) return false;                               // nothing recorded here
                outLo = (float) mnA[k] * (1.f / 32767.f); outHi = (float) mxA[k] * (1.f / 32767.f);
                return true;
            };
            auto yOf = [&](float v) { return mid - juce::jlimit(-1.f, 1.f, v * ampZoom) * amp / ampZoom; };

            if (subsPerPx < 1.0)
            {
                // below one sample per pixel: draw the actual line through the samples (dots when there is room)
                g.saveState();
                g.reduceClipRegion(waveR);
                juce::Path line; bool started = false;
                const bool dots = subsPerPx < 1.0 / 6.0;
                const double total0 = (double) w0 * prism::kSub, viewSub = (double) spanCols * prism::kSub;
                const int64_t sFirst = (int64_t) std::floor(total0) - 1, sLast = (int64_t) std::ceil(total0 + viewSub) + 1;
                for (int64_t sIdx = sFirst; sIdx <= sLast; ++sIdx)
                {
                    float sLo, sHi;
                    if (! sliceAt(sIdx, sLo, sHi)) { started = false; continue; }
                    const float x = (float) waveR.getX() + (float) (((double) sIdx + 0.5 - total0) / viewSub * W);
                    const float y = yOf(0.5f * (sLo + sHi));
                    if (! started) { line.startNewSubPath(x, y); started = true; } else line.lineTo(x, y);
                    if (dots) g.fillRect(x - 1.5f, y - 1.5f, 3.f, 3.f);
                }
                g.strokePath(line, juce::PathStrokeType(1.4f));
                g.restoreState();
            }
            else
            {
                const double perPx = (double) spanCols * perCol / W;
                for (int x = 0; x < W; ++x)
                {
                    const int64_t s0 = (int64_t) std::floor(((double) w0 + (double) x / W * spanCols) * perCol);
                    const int64_t s1 = juce::jmax(s0 + 1, (int64_t) std::floor(((double) w0 + (double) (x + 1) / W * spanCols) * perCol));
                    (void) perPx;
                    float mn = 1e9f, mx = -1e9f;
                    for (int64_t sIdx = s0; sIdx < s1; ++sIdx)
                    {
                        float sLo, sHi;
                        if (sliceAt(sIdx, sLo, sHi)) { mn = juce::jmin(mn, sLo); mx = juce::jmax(mx, sHi); }
                    }
                    if (mn > mx) continue;
                    const float y0 = yOf(mx), y1 = yOf(mn);
                    g.drawVerticalLine(waveR.getX() + x, y0, juce::jmax(y0 + 1.f, y1));
                }
            }
        }
        if (! waveR.isEmpty())
        {
            g.setColour(cyber::purple.withAlpha(0.35f));
            g.drawHorizontalLine((int) mid, (float) waveR.getX(), (float) waveR.getRight());
            g.setColour(cyber::dim); g.setFont(cyber::mono(11.f));
            if (pv("showLabels") > 0.5f) g.drawText("amp x" + juce::String(ampZoom, 1), waveR.getX() + 3, waveR.getY() + 2, 70, 12, juce::Justification::left);
        }

        const double anchorBeats = 4.0 * (double) (int) pv("anchor");
        drawBeatGrid(g, specR, waveR, loop ? anchorBeats + (double) loopView / colsPerBeat
                                           : ppqAtTotal - (double) (total - w0) / colsPerBeat);

        // playhead (loop mode) / status
        if (loop && loopHeadF >= (double) loopView && loopHeadF < (double) (loopView + spanCols))
        {
            const int px = specR.getX() + (int) ((loopHeadF - (double) loopView) / spanCols * specR.getWidth());
            g.setColour(cyber::cyan.withAlpha(0.9f));
            g.drawVerticalLine(px, (float) topY, (float) (waveR.isEmpty() ? specR.getBottom() : waveR.getBottom()));
        }
        g.setColour(loop || following ? cyber::cyan : cyber::magenta);
        g.setFont(cyber::mono(11.f, true));
        g.drawText(juce::String(loop ? "LOOP  " : following ? "LIVE  " : "BROWSE  ") + juce::String((int) (windowBeats / 4)) + " BAR  "
                   + juce::String(bpmNow, 1) + " BPM" + (hostSynced ? " (HOST)" : "") + "  ZOOM x" + juce::String(zoom, 1),
                   statusRect(hasSpec ? specR : waveR), juce::Justification::centredRight);

        // hover readout
        if (pv("showInfo") > 0.5f && hover.x >= 0 && hover.y < waveR.getBottom() && ! splitHover)
        {
            juce::String s;
            if (hover.y < specR.getBottom())
            {
                const float f = lo * std::exp(std::log(hi / lo) * (float) (specR.getBottom() - hover.y) / (float) specR.getHeight());
                const float nf = 69.0f + 12.0f * std::log2(f / 440.0f);
                const int note = juce::roundToInt(nf);
                static const char* names[] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
                s = juce::String(f, 1) + " Hz  " + names[((note % 12) + 12) % 12] + juce::String(note / 12 - 1)
                    + " " + juce::String((int) std::round(100.f * (nf - (float) note))) + "c   ";
            }
            if (loop)       // position inside the loop as bar.beat plus time from the loop start
            {
                const double col = (double) loopView + (double) (hover.x - specR.getX()) / juce::jmax(1, specR.getWidth()) * spanCols;
                const double q = anchorBeats + col / colsPerBeat;
                s << "bar " << (int) std::floor(q / 4.0) + 1 << "." << (int) std::floor(std::fmod(q, 4.0)) + 1
                  << "  " << juce::String(col * prism::kHop / proc.sampleRate.load() * 1000.0, 0) << " ms";
            }
            else
            {
                const int64_t d = w0 + (int64_t) ((double) (hover.x - specR.getX()) / juce::jmax(1, specR.getWidth()) * spanCols);
                const int64_t col = srcOf(d);
                if (col >= 0)
                    s << "-" << juce::String((double) (total - col) * prism::kHop / proc.sampleRate.load(), 3) << " s";
            }
            g.setFont(cyber::mono(12.f)); g.setColour(juce::Colours::black.withAlpha(0.8f)); g.fillRect(specR.getX() + 8, topY + 4, 270, 16);
            g.setColour(cyber::text);
            g.drawText(s, specR.getX() + 12, topY + 4, 264, 16, juce::Justification::left);
        }
    }

    void paintOverChildren(juce::Graphics& g) override
    {
        cyber::neonFrame(g, getLocalBounds().toFloat().reduced(0.5f), cyber::purple, 8.f);
    }

    // ---- interaction ----
    void mouseMove(const juce::MouseEvent& e) override
    {
        hover = e.getPosition();
        const bool h = std::get<1>(layoutRects(getLocalBounds().withTrimmedBottom(12))).expanded(0, 3).contains(hover);
        if (h != splitHover) { splitHover = h; setMouseCursor(h ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor); }
        repaintHoverAreas();
    }
    void mouseUp(const juce::MouseEvent&) override { saveView(); }
    void mouseExit(const juce::MouseEvent&) override { hover = { -1, -1 }; splitHover = false; repaintHoverAreas(); }
    void mouseDown(const juce::MouseEvent&) override
    { draggingSplit = splitHover; dragStartView = loopMode() ? (int64_t) loopView : windowStart(); }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (draggingSplit)
        {
            const auto area = getLocalBounds().withTrimmedBottom(12);
            split = juce::jlimit(0.f, 1.f, (float) (e.y - area.getY()) / (float) juce::jmax(1, area.getHeight()));
            if (split < 0.05f) split = 0.f;          // snap shut: spectrogram hidden
            else if (split > 0.95f) split = 1.f;     // snap shut: waveform hidden
            proc.apvts.state.setProperty("split", (double) split, nullptr);
            repaint(); return;
        }
        const int64_t shift = (int64_t) std::llround((double) e.getDistanceFromDragStartX() / juce::jmax(1, getWidth()) * spanCols);
        if (loopMode()) { loopView = (int) (dragStartView - shift); clampLoopView(); repaint(); return; }
        if (following) { following = false; }
        viewStart = dragStartView - shift;
        clampView(); repaint();
    }
    void mouseDoubleClick(const juce::MouseEvent&) override
    {
        if (loopMode()) { zoom = 1.f; updateTimebase(); loopView = 0; saveView(); }   // show the whole loop again
        else following = true;
        repaint();
    }

    // Wheel = scroll horizontally through time. Ctrl+wheel = zoom time. Alt+wheel over the waveform = zoom amplitude.
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wd) override
    {
        const auto waveR = std::get<2>(layoutRects(getLocalBounds().withTrimmedBottom(12)));
        const float dy = wd.deltaY != 0 ? wd.deltaY : wd.deltaX;
        if (e.mods.isAltDown() && waveR.contains(e.getPosition()))
        { ampZoom = juce::jlimit(1.f, 64.f, ampZoom * std::exp(dy * 1.5f)); saveView(); repaint(); return; }
        if (e.mods.isCtrlDown())
        {
            // zoom time around the mouse (the spot under the cursor stays put)
            const double fx = juce::jlimit(0.0, 1.0, (double) e.x / juce::jmax(1, getWidth()));
            const int64_t anchor = (loopMode() ? (int64_t) loopView : windowStart()) + (int64_t) (fx * spanCols);
            zoom = juce::jlimit(1.f, 2048.f, zoom * std::exp(dy * 1.5f));   // 1 = whole bar window; deep enough to see single samples
            updateTimebase();
            if (loopMode()) { loopView = (int) (anchor - (int64_t) (fx * spanCols)); clampLoopView(); }
            else if (! following) { viewStart = anchor - (int64_t) (fx * spanCols); clampView(); }
            saveView(); repaint(); return;
        }
        // horizontal scroll: wheel up/left goes earlier in the loop, down/right later
        if (loopMode()) { loopView -= (int) std::llround(dy * spanCols * 0.5); clampLoopView(); saveView(); repaint(); return; }
        if (following) { viewStart = windowStart(); following = false; }
        viewStart -= (int64_t) std::llround(dy * spanCols * 0.5);
        if (viewStart >= total - spanCols) following = true;       // scrolled back to the live edge
        clampView(); repaint();
    }
private:
    static int64_t floorDiv(int64_t a, int64_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
    float pv(const char* id) const { return proc.apvts.getRawParameterValue(id)->load(); }

    // Remember zoom, scroll spot and splitter so the plugin reopens where it was left.
    void saveView()
    {
        proc.apvts.state.setProperty("zoom", (double) zoom, nullptr);
        proc.apvts.state.setProperty("ampZoom", (double) ampZoom, nullptr);
        proc.apvts.state.setProperty("loopView", loopView, nullptr);
        proc.apvts.state.setProperty("split", (double) split, nullptr);
    }

    // Status line sits under the logo (top right); in a narrow window it is dropped to keep the viewport clean.
    juce::Rectangle<int> statusRect(juce::Rectangle<int> r) const
    {
        if (getWidth() < 560 || pv("showStatus") < 0.5f) return {};
        r.removeFromTop(24);
        return r.removeFromTop(14).removeFromRight(330);
    }

    // Hovering only changes the small readout box and the splitter, so repaint just those, not the whole panel.
    void repaintHoverAreas()
    {
        auto [s, sp, w] = layoutRects(getLocalBounds().withTrimmedBottom(12));
        repaint(s.getX() + 8, (s.isEmpty() ? w.getY() : s.getY()) + 4, 270, 16);
        repaint(sp.expanded(0, 3));
    }

    std::tuple<juce::Rectangle<int>, juce::Rectangle<int>, juce::Rectangle<int>> layoutRects(juce::Rectangle<int> a) const
    {
        // The middle bar decides everything: dragged fully up (split == 0) the spectrogram is gone,
        // fully down (split == 1) the waveform is gone. A thin handle stays so it can be dragged back.
        constexpr int kHandle = 8;
        if (split <= 0.f)                       // spectrogram collapsed, waveform fills the panel
        {
            auto sp = a.removeFromTop(kHandle);
            return { juce::Rectangle<int>(a.getX(), sp.getY(), a.getWidth(), 0), sp, a };
        }
        if (split >= 1.f)                       // waveform collapsed, spectrogram fills the panel
        {
            auto sp = a.removeFromBottom(kHandle);
            return { a, sp, juce::Rectangle<int>(a.getX(), sp.getBottom(), a.getWidth(), 0) };
        }
        const int specH = juce::jlimit(18, juce::jmax(18, a.getHeight() - 24), (int) (split * (float) a.getHeight()));
        auto spec = a.removeFromTop(specH);
        auto sp = a.removeFromTop(6);
        return { spec, sp, a };
    }

    int64_t windowStart() const
    {
        if (! following) return viewStart;
        return total - spanCols;                                                   // scroll
    }
    bool loopMode() const { return (int) pv("display") == 0; }
    void clampLoopView() { loopView = juce::jlimit(0, juce::jmax(0, loopCols - spanCols), loopView); }

    // Forget everything stored in the loop (bar length, tempo or anchor changed, so slots no longer line up).
    void clearLoop()
    {
        image.clear(image.getBounds(), juce::Colours::black);
        std::fill(wsMin.begin(), wsMin.end(), kEmptyMin);  std::fill(wsMax.begin(), wsMax.end(), kEmptyMax);
        std::fill(wcMin.begin(), wcMin.end(), kEmptyMin);  std::fill(wcMax.begin(), wcMax.end(), kEmptyMax);
        loopHeadFree = 0;
    }

    // Tempo / bar bookkeeping. Uses host BPM + PPQ when the DAW provides them, else the manual BPM.
    void updateTimebase()
    {
        const float sr = proc.sampleRate.load();
        windowBeats = 4.0 * (double) (1 << juce::jlimit(0, 3, (int) pv("bars")));
        const bool hv = proc.hostValid.load() && proc.hostBpm.load() > 1.0;
        bpmNow = hv ? proc.hostBpm.load() : (double) pv("bpm");
        colsPerBeat = 60.0 / bpmNow * (double) sr / (double) prism::kHop;
        const double base = juce::jlimit(64.0, (double) kCols, windowBeats * colsPerBeat);
        hostSynced = hv && proc.hostPlaying.load();
        ppqAtTotal = hostSynced ? proc.hostPpq.load() : (double) total / colsPerBeat;

        // The loop is `loopCols` columns long and begins on the chosen anchor bar (1-4).
        const int anchorIdx = (int) pv("anchor");
        const int newLoopCols = (int) std::lround(base);
        if (newLoopCols != loopCols || anchorIdx != lastAnchor)
        {
            loopCols = newLoopCols; lastAnchor = anchorIdx;
            clearLoop();
        }
        spanCols = juce::jlimit(2, loopCols, (int) std::lround(base / (double) zoom));
        clampLoopView();
    }

    // Bar (bright, numbered) and beat (dim) lines across both views.
    // qLow = beat position at the left edge of the visible window.
    void drawBeatGrid(juce::Graphics& g, juce::Rectangle<int> specR, juce::Rectangle<int> waveR, double qLow)
    {
        const double qHigh = qLow + (double) spanCols / colsPerBeat;
        const bool beatsToo = (qHigh - qLow) <= 64.0;
        const int top = specR.isEmpty() ? waveR.getY() : specR.getY();
        const int bottom = waveR.isEmpty() ? specR.getBottom() : waveR.getBottom();
        g.setFont(cyber::mono(11.f, true));
        for (double q = std::ceil(qLow - 1e-6); q <= qHigh + 1e-6; q += 1.0)
        {
            const bool isBar = std::fmod(std::fmod(q, 4.0) + 4.0, 4.0) < 1e-6;
            if (! isBar && ! beatsToo) continue;
            const int x = specR.getX() + (int) std::lround((q - qLow) * colsPerBeat / (double) spanCols * (double) specR.getWidth());
            g.setColour(isBar ? cyber::purple.withAlpha(0.65f) : cyber::purple.withAlpha(0.18f));
            g.drawVerticalLine(x, (float) top, (float) bottom);
            if (isBar && pv("showLabels") > 0.5f)
            {
                const int barNo = (int) std::floor(q / 4.0) + 1;
                g.setColour(cyber::text);
                g.drawText(juce::String(barNo), x + 3, top + 2, 40, 12, juce::Justification::left);
            }
        }
    }
    void clampView()
    {
        const int64_t lo = juce::jmax<int64_t>(0, total - kCols);
        viewStart = juce::jlimit(lo - spanCols / 2, juce::jmax(lo, total - spanCols / 2), viewStart);
    }
    // Maps a displayed absolute column to the stored column holding its data (-1 if none).
    int64_t srcOf(int64_t d) const
    {
        if (d < 0 || d >= total || d < total - kCols) return -1;
        return d;
    }

    // Draw stored columns [from, from+count) at the screen position of displayed columns starting at dispFrom.
    void drawRun(juce::Graphics& g, juce::Rectangle<int> r, int64_t from, int64_t count, int64_t dispFrom,
                 int64_t winStart, int srcY, int srcH)
    {
        while (count > 0)
        {
            const int first = (int) (from % kCols);
            const int n = (int) juce::jmin<int64_t>(count, kCols - first);
            const double x0 = (double) (dispFrom - winStart) / spanCols * r.getWidth();
            const double x1 = (double) (dispFrom + n - winStart) / spanCols * r.getWidth();
            const int ix0 = r.getX() + (int) std::floor(x0), ix1 = r.getX() + (int) std::ceil(x1);
            g.drawImage(image, ix0, r.getY(), juce::jmax(1, ix1 - ix0), r.getHeight(), first, srcY, n, srcH);
            from += n; dispFrom += n; count -= n;
        }
    }

    void scrollBarMoved(juce::ScrollBar*, double newStart) override
    {
        if (updatingBar) return;
        if (loopMode()) { loopView = (int) newStart; clampLoopView(); saveView(); repaint(); return; }
        following = false; viewStart = (int64_t) newStart; clampView(); repaint();
    }

    void timerCallback() override
    {
        updateTimebase();
        // Freeze = stop following; history keeps recording so nothing is lost.
        const bool fz = pv("freeze") > 0.5f;
        if (fz && ! wasFrozen) { viewStart = windowStart(); following = false; }
        if (! fz && wasFrozen) following = true;
        wasFrozen = fz;

        if (colourIdx != (int) pv("colourMap") || lut[0].isTransparent())
            buildLut((int) pv("colourMap"));

        const float fl = pv("floorDb"), ce = juce::jmax(fl + 6.f, pv("ceilDb"));
        const float tilt = pv("tilt");
        const float sr = proc.sampleRate.load();
        if (sr != lastSr)                       // band centre tables only change with the sample rate
        {
            lastSr = sr;
            const float ratio = std::pow(juce::jmin(prism::kMaxHz, 0.49f * sr) / prism::kMinHz, 1.f / prism::kBands);
            for (int b = 0; b < prism::kBands; ++b)
                bandLog2[(size_t) b] = std::log2(prism::kMinHz * std::pow(ratio, (float) b) / 1000.f);
        }

        auto writeCol = [&](juce::Image::BitmapData& bd, int x, const prism::Column& col)
        {
            for (int b = 0; b < prism::kBands; ++b)
            {
                const float v = col.db[(size_t) b] + tilt * bandLog2[(size_t) b];   // Map Bias
                const float t = juce::jlimit(0.f, 1.f, (v - fl) / (ce - fl));
                bd.setPixelColour(x, prism::kBands - 1 - b, lut[(size_t) (t * 255.f)]);
            }
            for (int j = 0; j < prism::kSub; ++j)
            {
                wsMin[(size_t) (x * prism::kSub + j)] = toI16(col.sMin[(size_t) j]);
                wsMax[(size_t) (x * prism::kSub + j)] = toI16(col.sMax[(size_t) j]);
            }
            constexpr int per = prism::kSub / kCoarse;
            for (int j = 0; j < kCoarse; ++j)                        // build the coarse level once per column
            {
                int16_t lo = kEmptyMin, hi = kEmptyMax;
                for (int q = 0; q < per; ++q)
                {
                    lo = juce::jmin(lo, wsMin[(size_t) (x * prism::kSub + j * per + q)]);
                    hi = juce::jmax(hi, wsMax[(size_t) (x * prism::kSub + j * per + q)]);
                }
                wcMin[(size_t) (x * kCoarse + j)] = lo; wcMax[(size_t) (x * kCoarse + j)] = hi;
            }
        };

        prism::Column c;
        bool any = false;
        const bool loop = loopMode();
        {
            juce::Image::BitmapData bd(image, juce::Image::BitmapData::writeOnly);
            if (loop)
            {
                // Loop-locked: every column goes to the slot that matches the playhead's position in the
                // bar loop, so a later pass only overwrites its own slot and nothing ever shifts.
                batch.clear();
                while (proc.columns.pop(c)) batch.push_back(c);
                const int m = (int) batch.size();
                total += m;
                updateTimebase();

                const bool hostPresent = proc.hostValid.load();
                const bool recording = (! hostPresent || proc.hostPlaying.load()) && pv("freeze") < 0.5f;
                double phase = 0.0;
                if (hostPresent)
                {
                    // Follow Ableton's playbar exactly: host position, advanced by the time since the last audio
                    // block while playing (smooth at 60 fps), and still tracking it when Ableton is stopped.
                    double ppq = proc.hostPpq.load();
                    if (proc.hostPlaying.load())
                    {
                        const double dt = juce::jlimit(0.0, 0.05, (juce::Time::getMillisecondCounterHiRes() - proc.hostPpqTime.load()) * 0.001);
                        ppq += dt * bpmNow / 60.0;
                    }
                    const double anchorBeats = 4.0 * (double) (int) pv("anchor");
                    double ph = std::fmod(ppq - anchorBeats, windowBeats);
                    if (ph < 0) ph += windowBeats;
                    loopHeadF = std::fmod(ph * colsPerBeat, (double) loopCols);          // playbar: exact position
                    phase = std::fmod(loopHeadF - kLatencyCols + loopCols, (double) loopCols);   // data: columns trail the clock a little
                }
                else
                {
                    if (recording && m > 0) loopHeadFree = (loopHeadFree + m) % loopCols;
                    phase = loopHeadF = (double) loopHeadFree;
                }

                if (recording && m > 0)
                {
                    const int head = (int) std::floor(phase) % loopCols;
                    for (int i = 0; i < m; ++i)
                    {
                        const int slot = ((head - (m - 1 - i)) % loopCols + loopCols) % loopCols;
                        writeCol(bd, slot, batch[(size_t) i]);
                    }
                    any = true;
                }
            }
            else
            {
                while (proc.columns.pop(c))
                {
                    writeCol(bd, (int) (total % kCols), c);
                    ++total; any = true;
                }
                updateTimebase();
                if (! following) clampView();
            }
        }

        updatingBar = true;
        if (loop)
        {
            bar.setRangeLimits(0.0, (double) loopCols);
            bar.setCurrentRange((double) loopView, (double) spanCols, juce::dontSendNotification);
        }
        else
        {
            const double lo = (double) juce::jmax<int64_t>(0, total - kCols);
            bar.setRangeLimits(lo, (double) juce::jmax<int64_t>((int64_t) lo + spanCols, total));
            bar.setCurrentRange((double) windowStart(), (double) spanCols, juce::dontSendNotification);
        }
        updatingBar = false;

        // Repaint only when something visible changed (new data, playbar moved a pixel, or a setting changed).
        const std::array<float, 14> now { pv("floorDb"), pv("ceilDb"), pv("minHz"), pv("maxHz"), pv("tilt"), pv("colourMap"),
                                          pv("display"), pv("bars"), pv("anchor"), pv("bpm"), (float) bpmNow, pv("showInfo"), pv("showStatus"), pv("showLabels") };
        const int playPx = (int) ((loopHeadF - (double) loopView) / juce::jmax(1, spanCols) * (double) juce::jmax(1, getWidth()));
        if (any || now != lastParams || (loop && playPx != lastPlayPx)) { lastParams = now; lastPlayPx = playPx; repaint(); }
    }

    void buildLut(int idx)
    {
        colourIdx = idx;
        using J = juce::Colour;
        std::vector<J> s;
        switch (idx)
        {   // 5-stop approximations of the matplotlib maps; 0 = original black/purple map
            case 0: s = { J(0xff03010a), J(0xff2a0a5e), J(0xff8a1fd8), J(0xffff2bd6), J(0xffd9fbff) }; break;
            case 1: s = { J(0xff440154), J(0xff3b528b), J(0xff21918c), J(0xff5ec962), J(0xfffde725) }; break;
            case 2: s = { J(0xff000004), J(0xff51127c), J(0xffb73779), J(0xfffc8961), J(0xfffcfdbf) }; break;
            case 3: s = { J(0xff000004), J(0xff56106e), J(0xffbb3754), J(0xfff98e09), J(0xfffcffa4) }; break;
            case 4: s = { J(0xff0d0887), J(0xff7e03a8), J(0xffcc4678), J(0xfff89441), J(0xfff0f921) }; break;
            case 5: s = { J(0xff000000), J(0xff404040), J(0xff808080), J(0xffc0c0c0), J(0xffffffff) }; break;
            default: s = { J(0xff02040a), J(0xff0b3d91), J(0xff1fa3ec), J(0xff9be7ff), J(0xffffffff) }; break;
        }
        juce::ColourGradient grad(s.front(), 0, 0, s.back(), 255, 0, false);
        for (size_t i = 1; i + 1 < s.size(); ++i) grad.addColour((double) i / (double) (s.size() - 1), s[i]);
        for (int i = 0; i < 256; ++i) lut[(size_t) i] = grad.getColourAtPosition((double) i / 255.0);
    }

    Vst1Processor& proc;
    juce::Image image;
    std::vector<int16_t> wsMin, wsMax;         // sample-accurate min/max, kSub slices per column
    std::vector<int16_t> wcMin, wcMax;         // the same, reduced to kCoarse slices per column
    std::array<juce::Colour, 256> lut {};
    juce::ScrollBar bar;

    int64_t total = 0;            // columns received so far (absolute time)
    int64_t viewStart = 0;        // left edge when browsing
    int64_t dragStartView = 0;
    int spanCols = 1024;          // visible columns = bar window / zoom
    float zoom = 1.f;             // 1 = the whole bar window
    double windowBeats = 16.0, bpmNow = 120.0, colsPerBeat = 40.0, ppqAtTotal = 0.0;
    // loop-locked storage: slot index = position inside the bar loop (0 .. loopCols-1)
    static constexpr double kLatencyCols = 1.0;   // analysis lag compensation, in columns (~21 ms @ 48 kHz)
    int loopCols = 375, lastAnchor = -1, loopView = 0, loopHeadFree = 0;
    double loopHeadF = 0.0;
    float lastSr = 0.f; int lastPlayPx = -1; std::array<float, 14> lastParams {};
    std::array<float, prism::kBands> bandLog2 {};   // log2(band centre / 1 kHz), for the tilt control
    std::vector<prism::Column> batch;
    bool hostSynced = false;
    float ampZoom = 1.f;
    float split = 0.7f;           // spectrogram share of the height
    int colourIdx = -1;
    bool following = true, wasFrozen = false, updatingBar = false, splitHover = false, draggingSplit = false;
    juce::Point<int> hover { -1, -1 };
};
































