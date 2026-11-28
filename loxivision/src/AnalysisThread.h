// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Loxive
#pragma once
#include "Shared.h"
#include <juce_dsp/juce_dsp.h>

namespace prism
{
// Runs FFTs off the audio thread. Reads stereo samples, builds mid, windows, FFTs and
// publishes log-spaced dB columns. Modes: 0 Transient(1024) 1 All-round(4096) 2 Harmonic(16384).
class AnalysisThread : public juce::Thread
{
public:
    AnalysisThread(SampleFifo& in, ColumnFifo& out)
        : juce::Thread("loxivision analysis"), input(in), output(out)
    {
        for (int m = 0; m < 3; ++m)
        {
            fftSize[m] = 1024 << (2 * m);                       // 1024, 4096, 16384
            fft[m] = std::make_unique<juce::dsp::FFT>(10 + 2 * m);
            window[m] = std::make_unique<juce::dsp::WindowingFunction<float>>(
                (size_t) fftSize[m], juce::dsp::WindowingFunction<float>::blackmanHarris, false);
            float sum = 0; std::vector<float> w((size_t) fftSize[m], 1.0f);
            window[m]->multiplyWithWindowingTable(w.data(), w.size());
            for (float v : w) sum += v;
            winSum[m] = sum;
        }
        history.assign(16384, 0.0f);
        scratch.assign(16384 * 2, 0.0f);
    }
    ~AnalysisThread() override { stopThread(2000); }

    std::atomic<int>   mode { 1 };
    std::atomic<float> sampleRate { 48000.f };

    void run() override
    {
        std::vector<float> l(kHop), r(kHop);
        while (! threadShouldExit())
        {
            if (input.available() < kHop) { wait(4); continue; }
            input.pop(l.data(), r.data(), kHop);

            float mn = 1e9f, mx = -1e9f;
            float sMn[kSub], sMx[kSub];
            for (int j = 0; j < kSub; ++j) { sMn[j] = 1e9f; sMx[j] = -1e9f; }
            for (int i = 0; i < kHop; ++i)
            {
                const float m = 0.5f * (l[(size_t) i] + r[(size_t) i]);   // channel-mode stage hook
                history[(size_t) ((writePos + i) & 16383)] = m;
                mn = juce::jmin(mn, m); mx = juce::jmax(mx, m);
                const int j = i / (kHop / kSub);
                sMn[j] = juce::jmin(sMn[j], m); sMx[j] = juce::jmax(sMx[j], m);
            }
            writePos = (writePos + kHop) & 16383;

            const int md = juce::jlimit(0, 2, mode.load());
            const float sr = sampleRate.load();
            if (md != tabMode || sr != tabSr) buildTable(md, sr);

            const int n = fftSize[md];
            for (int i = 0; i < n; ++i)
                scratch[(size_t) i] = history[(size_t) ((writePos - n + i) & 16383)];
            std::fill(scratch.begin() + n, scratch.begin() + 2 * n, 0.0f);
            window[md]->multiplyWithWindowingTable(scratch.data(), (size_t) n);
            fft[md]->performFrequencyOnlyForwardTransform(scratch.data());   // n/2+1 magnitudes

            Column c;
            c.wmin = mn; c.wmax = mx;
            for (int j = 0; j < kSub; ++j) { c.sMin[(size_t) j] = sMn[j]; c.sMax[(size_t) j] = sMx[j]; }
            const float norm = 2.0f / winSum[md];
            for (int b = 0; b < kBands; ++b)
            {
                const auto& t = table[(size_t) b];
                float mag;
                if (t.k1 - t.k0 < 1.0f)   // sparser than bins: interpolate (low end)
                {
                    const int k = (int) t.k0; const float f = t.k0 - (float) k;
                    mag = scratch[(size_t) k] * (1 - f) + scratch[(size_t) juce::jmin(k + 1, n / 2)] * f;
                }
                else                       // denser: take the peak in the band
                {
                    mag = 0;
                    for (int k = (int) t.k0; k <= (int) t.k1 && k <= n / 2; ++k) mag = juce::jmax(mag, scratch[(size_t) k]);
                }
                c.db[(size_t) b] = juce::Decibels::gainToDecibels(mag * norm, -150.0f);
            }
            output.push(c);
        }
    }

private:
    struct Range { float k0, k1; };
    void buildTable(int md, float sr)
    {
        tabMode = md; tabSr = sr; table.resize(kBands);
        const float fmax = juce::jmin(kMaxHz, 0.49f * sr);
        const float ratio = std::pow(fmax / kMinHz, 1.0f / (float) kBands);
        const float binHz = sr / (float) fftSize[md];
        for (int b = 0; b < kBands; ++b)
        {
            // row 0 = lowest frequency
            const float f0 = kMinHz * std::pow(ratio, (float) b), f1 = f0 * ratio;
            table[(size_t) b] = { f0 / binHz, f1 / binHz };
        }
    }

    SampleFifo& input; ColumnFifo& output;
    int fftSize[3] {}; float winSum[3] {};
    std::unique_ptr<juce::dsp::FFT> fft[3];
    std::unique_ptr<juce::dsp::WindowingFunction<float>> window[3];
    std::vector<float> history, scratch; int writePos = 0;
    std::vector<Range> table; int tabMode = -1; float tabSr = 0;
};
} // namespace prism




