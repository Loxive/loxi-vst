// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Loxive
#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout Vst1Processor::makeLayout()
{
    using namespace juce;
    APVTS::ParameterLayout p;
    p.add(std::make_unique<AudioParameterChoice>(ParameterID{"fftMode", 1}, "FFT Mode",
          StringArray{"Transient", "All-round", "Harmonic"}, 1));
    p.add(std::make_unique<AudioParameterChoice>(ParameterID{"colourMap", 1}, "Colour Map",
          StringArray{"Cyber", "Viridis", "Magma", "Inferno", "Plasma", "Grayscale", "Ice"}, 0));
    p.add(std::make_unique<AudioParameterChoice>(ParameterID{"display", 1}, "Display",
          StringArray{"Loop (locked)", "Scroll"}, 0));
    p.add(std::make_unique<AudioParameterChoice>(ParameterID{"bars", 1}, "Bars",
          StringArray{"1 bar", "2 bars", "4 bars", "8 bars"}, 0));
    p.add(std::make_unique<AudioParameterChoice>(ParameterID{"anchor", 1}, "Anchor",
          StringArray{"Anchor: bar 1", "Anchor: bar 2", "Anchor: bar 3", "Anchor: bar 4"}, 0));
    p.add(std::make_unique<AudioParameterFloat>(ParameterID{"bpm", 1}, "BPM (no host)",
          NormalisableRange<float>(40.f, 240.f, 0.1f), 120.f));
    p.add(std::make_unique<AudioParameterBool>(ParameterID{"freeze", 1}, "Freeze", false));
    p.add(std::make_unique<AudioParameterBool>(ParameterID{"showInfo", 1}, "Info readout", false));
    p.add(std::make_unique<AudioParameterBool>(ParameterID{"showStatus", 1}, "Status line", false));
    p.add(std::make_unique<AudioParameterBool>(ParameterID{"showLabels", 1}, "Scale labels", false));
    p.add(std::make_unique<AudioParameterBool>(ParameterID{"ownFrame", 1}, "Own title bar", true));
    p.add(std::make_unique<AudioParameterBool>(ParameterID{"alwaysOnTop", 1}, "Always on top", true));
    p.add(std::make_unique<AudioParameterFloat>(ParameterID{"floorDb", 1}, "Floor dB",
          NormalisableRange<float>(-140.f, -20.f, 1.f), -100.f));
    p.add(std::make_unique<AudioParameterFloat>(ParameterID{"ceilDb", 1}, "Ceiling dB",
          NormalisableRange<float>(-60.f, 6.f, 1.f), -10.f));
    p.add(std::make_unique<AudioParameterFloat>(ParameterID{"minHz", 1}, "Min Hz",
          NormalisableRange<float>(20.f, 2000.f, 0.f, 0.3f), 20.f));
    p.add(std::make_unique<AudioParameterFloat>(ParameterID{"maxHz", 1}, "Max Hz",
          NormalisableRange<float>(1000.f, 20000.f, 0.f, 0.3f), 20000.f));
    p.add(std::make_unique<AudioParameterFloat>(ParameterID{"tilt", 1}, "Map Bias dB/oct",
          NormalisableRange<float>(-6.f, 9.f, 0.1f), 3.f));
    return p;
}

Vst1Processor::Vst1Processor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "STATE", makeLayout())
{
    pMode = apvts.getRawParameterValue("fftMode");
    analysis.startThread(juce::Thread::Priority::normal);
}

Vst1Processor::~Vst1Processor() { analysis.stopThread(2000); }

void Vst1Processor::prepareToPlay(double sr, int)
{
    sampleRate = (float) sr;
    analysis.sampleRate = (float) sr;
}

bool Vst1Processor::isBusesLayoutSupported(const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo())
           && o == l.getMainInputChannelSet();
}

void Vst1Processor::processBlock(juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    // Analysis-only: audio is left untouched (zero latency). Just copy samples out.
    const int n = buf.getNumSamples();
    const float* l = buf.getReadPointer(0);
    const float* r = buf.getNumChannels() > 1 ? buf.getReadPointer(1) : l;
    analysis.mode = (int) pMode->load();
    if (auto* ph = getPlayHead())                     // tempo + position for bar sync (no allocation)
        if (auto pos = ph->getPosition())
        {
            const auto bpm = pos->getBpm(); const auto ppq = pos->getPpqPosition();
            hostBpm = bpm ? *bpm : 0.0; hostPpq = ppq ? *ppq : 0.0;
            hostPpqTime = juce::Time::getMillisecondCounterHiRes();
            hostPlaying = pos->getIsPlaying(); hostValid = bpm.hasValue() && ppq.hasValue();
        }
        else hostValid = false;
    samples.push(l, r, n);
}

juce::AudioProcessorEditor* Vst1Processor::createEditor() { return new Vst1Editor(*this); }

void Vst1Processor::getStateInformation(juce::MemoryBlock& d)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary(*xml, d);
}
void Vst1Processor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType())) apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Vst1Processor(); }













