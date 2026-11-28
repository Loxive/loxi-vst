// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Loxive
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Shapers.h"

class LoxisatuProcessor : public juce::AudioProcessor
{
public:
    LoxisatuProcessor();

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "loxisatu"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> meterIn { 0.f }, meterOut { 0.f };   // peak, linear, read by the UI

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout();
    float raw(const char* id) const { return apvts.getRawParameterValue(id)->load(); }

    static constexpr int kMaxOsOrder = 4;                  // 16x
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, kMaxOsOrder + 1> os;
    int curOs = -1;

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 4096 };
    juce::AudioBuffer<float> dryBuf;
    std::vector<float> gIn, gDrive, gComp, gLevel, gMix, gOut;      // per-sample, base rate

    juce::SmoothedValue<float> sIn, sDrive, sMix, sLevel, sOut;     // all in dB except mix
    std::array<sat::Shaper, 2> shaper;
    std::array<sat::DcBlock, 2> dc;
    std::array<float, 2> tapeLp {};

    // High-pass / low-pass on the wet signal (12 or 24 dB/oct = 1 or 2 cascaded stages), before or after the shaper.
    using Svf = juce::dsp::StateVariableTPTFilter<float>;
    std::array<std::array<Svf, 2>, 2> hpF, lpF;                 // [channel][cascade stage]
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> sHp { 20.f }, sLp { 20000.f };
    void applyFilters(juce::AudioBuffer<float>&, int nch, int n, float hpHz, float lpHz, int stages);
    double sr = 48000.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LoxisatuProcessor)
};

