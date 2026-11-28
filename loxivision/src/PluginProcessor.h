// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Loxive
#pragma once
#include "Shared.h"
#include "AnalysisThread.h"

class Vst1Processor : public juce::AudioProcessor
{
public:
    Vst1Processor();
    ~Vst1Processor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "loxivision"; }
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
    prism::ColumnFifo columns;
    std::atomic<float> sampleRate { 48000.f };
    std::atomic<double> hostBpm { 0.0 }, hostPpq { 0.0 }, hostPpqTime { 0.0 };   // hostPpqTime: ms clock at the last update
    std::atomic<bool> hostPlaying { false }, hostValid { false };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout();
    prism::SampleFifo samples;
    prism::AnalysisThread analysis { samples, columns };
    std::atomic<float>* pMode = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Vst1Processor)
};




