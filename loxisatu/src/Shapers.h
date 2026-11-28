// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Loxive
#pragma once
#include <cmath>
#include <algorithm>

// Waveshaping styles. Each style provides f(x) and its antiderivative F(x) so a first-order
// ADAA stage (y = (F(x) - F(x1)) / (x - x1)) can suppress aliasing on top of oversampling.
namespace sat
{
enum Style { CleanTube = 0, Tape, SoftClip, HardClip, Foldback, NumStyles };

inline const char* styleName(int s)
{
    static const char* n[] = { "Clean tube", "Tape", "Soft clip", "Hard clip", "Foldback" };
    return n[s];
}

inline float logcosh(float x)            // numerically safe log(cosh(x))
{
    x = std::abs(x);
    return x + std::log1p(std::exp(-2.0f * x)) - 0.69314718f;
}

constexpr float kTubeBias = 0.25f;       // asymmetry -> even harmonics (DC removed after the stage)

inline float f(int s, float x)
{
    switch (s)
    {
        case CleanTube: return std::tanh(x + kTubeBias) - std::tanh(kTubeBias);
        case Tape:      return std::tanh(x);
        case SoftClip:  return x / (1.0f + std::abs(x));
        case HardClip:  return std::clamp(x, -1.0f, 1.0f);
        default:        return std::sin(2.0f * x);                       // Foldback
    }
}

inline float F(int s, float x)
{
    switch (s)
    {
        case CleanTube: return logcosh(x + kTubeBias) - x * std::tanh(kTubeBias);
        case Tape:      return logcosh(x);
        case SoftClip:  { const float a = std::abs(x); return a - std::log1p(a); }
        case HardClip:  { const float a = std::abs(x); return a <= 1.0f ? 0.5f * x * x : a - 0.5f; }
        default:        return -0.5f * std::cos(2.0f * x);
    }
}

// Per-channel ADAA shaper state.
struct Shaper
{
    float x1 = 0.f, F1 = 0.f;
    int style = -1;

    void reset() { x1 = 0.f; F1 = 0.f; style = -1; }

    float process(int s, float x)
    {
        if (s != style) { style = s; x1 = x; F1 = F(s, x); }
        const float Fx = F(s, x);
        const float dx = x - x1;
        const float y = std::abs(dx) < 1e-4f ? f(s, 0.5f * (x + x1)) : (Fx - F1) / dx;
        x1 = x; F1 = Fx;
        return y;
    }
};

// One-pole DC blocker (~5 Hz) for asymmetric styles.
struct DcBlock
{
    float x1 = 0.f, y1 = 0.f, R = 0.999f;
    void setup(double sr) { R = (float) std::exp(-2.0 * 3.14159265358979 * 5.0 / sr); }
    void reset() { x1 = y1 = 0.f; }
    float process(float x) { const float y = x - x1 + R * y1; x1 = x; y1 = y; return y; }
};
} // namespace sat

