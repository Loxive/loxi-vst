// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Loxive
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>

namespace prism
{
constexpr int kBands   = 768;   // log-spaced rows published per spectrogram column
constexpr int kHop     = 1024;  // samples per column (fixed time step, any FFT mode)
constexpr int kSub     = 1024;  // waveform min/max slices per column (kHop/kSub = 1: every sample is kept)
constexpr float kMinHz = 20.0f;
constexpr float kMaxHz = 20000.0f;

// One spectrogram column + the true waveform min/max of the same time slice.
struct Column
{
    std::array<float, kBands> db {};
    float wmin = 0.f, wmax = 0.f;
    std::array<float, kSub> sMin {}, sMax {};
};

// Single-producer / single-consumer ring of stereo samples (audio thread -> analysis thread).
class SampleFifo
{
public:
    static constexpr int kSize = 1 << 17;
    SampleFifo() : fifo(kSize) { buf[0].resize(kSize); buf[1].resize(kSize); }

    void push(const float* l, const float* r, int n) noexcept
    {
        int s1, z1, s2, z2;
        fifo.prepareToWrite(n, s1, z1, s2, z2);   // writes what fits, drops the rest
        copy(0, s1, z1, l, 0); copy(1, s1, z1, r, 0);
        copy(0, s2, z2, l, z1); copy(1, s2, z2, r, z1);
        fifo.finishedWrite(z1 + z2);
    }
    int available() const noexcept { return fifo.getNumReady(); }
    void pop(float* l, float* r, int n) noexcept
    {
        int s1, z1, s2, z2;
        fifo.prepareToRead(n, s1, z1, s2, z2);
        for (int i = 0; i < z1; ++i) { l[i] = buf[0][(size_t) (s1 + i)]; r[i] = buf[1][(size_t) (s1 + i)]; }
        for (int i = 0; i < z2; ++i) { l[z1 + i] = buf[0][(size_t) (s2 + i)]; r[z1 + i] = buf[1][(size_t) (s2 + i)]; }
        fifo.finishedRead(z1 + z2);
    }
    void reset() noexcept { fifo.reset(); }

private:
    void copy(int ch, int start, int count, const float* src, int srcOff) noexcept
    { for (int i = 0; i < count; ++i) buf[(size_t) ch][(size_t) (start + i)] = src[srcOff + i]; }
    juce::AbstractFifo fifo;
    std::vector<float> buf[2];
};

// Analysis thread -> UI: ring of finished columns.
class ColumnFifo
{
public:
    static constexpr int kSize = 512;
    ColumnFifo() : fifo(kSize), cols((size_t) kSize) {}
    bool push(const Column& c) noexcept
    {
        int s1, z1, s2, z2; fifo.prepareToWrite(1, s1, z1, s2, z2);
        if (z1 + z2 == 0) return false;
        cols[(size_t) (z1 ? s1 : s2)] = c; fifo.finishedWrite(1); return true;
    }
    bool pop(Column& c) noexcept
    {
        int s1, z1, s2, z2; fifo.prepareToRead(1, s1, z1, s2, z2);
        if (z1 + z2 == 0) return false;
        c = cols[(size_t) (z1 ? s1 : s2)]; fifo.finishedRead(1); return true;
    }
    void reset() noexcept { fifo.reset(); }
private:
    juce::AbstractFifo fifo;
    std::vector<Column> cols;
};
} // namespace prism



