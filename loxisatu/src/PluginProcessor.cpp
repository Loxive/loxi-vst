// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Loxive
#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout LoxisatuProcessor::makeLayout()
{
    using namespace juce;
    APVTS::ParameterLayout p;
    auto dB = [](float lo, float hi) { return NormalisableRange<float>(lo, hi, 0.1f); };
    p.add(std::make_unique<AudioParameterFloat>(ParameterID{"inGain", 1}, "Input", dB(-24.f, 24.f), 0.f));
    p.add(std::make_unique<AudioParameterFloat>(ParameterID{"drive", 1}, "Drive", dB(0.f, 48.f), 12.f));
    StringArray styles; for (int i = 0; i < sat::NumStyles; ++i) styles.add(sat::styleName(i));
    p.add(std::make_unique<AudioParameterChoice>(ParameterID{"style", 1}, "Style", styles, 0));
    p.add(std::make_unique<AudioParameterChoice>(ParameterID{"os", 1}, "Oversampling",
          StringArray{"Off", "2x", "4x", "8x", "16x"}, 2));
    p.add(std::make_unique<AudioParameterBool>(ParameterID{"autoGain", 1}, "Auto gain", true));
    p.add(std::make_unique<AudioParameterFloat>(ParameterID{"hpFreq", 1}, "High-pass",
          NormalisableRange<float>(20.f, 2000.f, 0.f, 0.3f), 20.f));
    p.add(std::make_unique<AudioParameterFloat>(ParameterID{"lpFreq", 1}, "Low-pass",
          NormalisableRange<float>(500.f, 20000.f, 0.f, 0.3f), 20000.f));
    p.add(std::make_unique<AudioParameterChoice>(ParameterID{"filterSlope", 1}, "Filter slope",
          StringArray{"12 dB/oct", "24 dB/oct"}, 0));
    p.add(std::make_unique<AudioParameterBool>(ParameterID{"filterPre", 1}, "Filter before drive", false));
    p.add(std::make_unique<AudioParameterFloat>(ParameterID{"level", 1}, "Level", dB(-24.f, 12.f), 0.f));
    p.add(std::make_unique<AudioParameterFloat>(ParameterID{"mix", 1}, "Mix",
          NormalisableRange<float>(0.f, 100.f, 0.1f), 100.f));
    p.add(std::make_unique<AudioParameterFloat>(ParameterID{"outGain", 1}, "Output", dB(-24.f, 12.f), 0.f));
    return p;
}

LoxisatuProcessor::LoxisatuProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "STATE", makeLayout())
{
}

bool LoxisatuProcessor::isBusesLayoutSupported(const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo())
           && o == l.getMainInputChannelSet();
}

void LoxisatuProcessor::prepareToPlay(double sampleRate, int block)
{
    sr = sampleRate;
    for (int k = 0; k <= kMaxOsOrder; ++k)
    {
        os[(size_t) k] = std::make_unique<juce::dsp::Oversampling<float>>(
            2, (size_t) k, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        os[(size_t) k]->initProcessing((size_t) block);
    }
    dryDelay.prepare({ sampleRate, (juce::uint32) block, 2 });
    dryBuf.setSize(2, block);
    for (auto* v : { &gIn, &gDrive, &gComp, &gLevel, &gMix, &gOut }) v->assign((size_t) block, 1.f);

    for (auto* s : { &sIn, &sDrive, &sLevel, &sOut }) s->reset(sampleRate, 0.02);
    sMix.reset(sampleRate, 0.02);
    sIn.setCurrentAndTargetValue(raw("inGain"));   sDrive.setCurrentAndTargetValue(raw("drive"));
    sLevel.setCurrentAndTargetValue(raw("level")); sOut.setCurrentAndTargetValue(raw("outGain"));
    sMix.setCurrentAndTargetValue(raw("mix") * 0.01f);

    for (auto& d : dc) { d.setup(sampleRate * 16.0); d.reset(); }

    const juce::dsp::ProcessSpec mono { sampleRate, (juce::uint32) block, 1 };
    for (size_t ch = 0; ch < 2; ++ch)
        for (size_t s = 0; s < 2; ++s)
        {
            hpF[ch][s].prepare(mono); hpF[ch][s].setType(juce::dsp::StateVariableTPTFilterType::highpass); hpF[ch][s].setResonance(0.7071f);
            lpF[ch][s].prepare(mono); lpF[ch][s].setType(juce::dsp::StateVariableTPTFilterType::lowpass);  lpF[ch][s].setResonance(0.7071f);
            hpF[ch][s].reset(); lpF[ch][s].reset();
        }
    sHp.reset(sampleRate, 0.03); sLp.reset(sampleRate, 0.03);
    sHp.setCurrentAndTargetValue(raw("hpFreq")); sLp.setCurrentAndTargetValue(raw("lpFreq"));
    for (auto& s : shaper) s.reset();
    tapeLp = {};
    curOs = -1;                                    // force latency / delay update on first block
}

void LoxisatuProcessor::processBlock(juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buf.getNumSamples();
    const int nch = juce::jmin(2, buf.getNumChannels());
    if (n == 0 || nch == 0) return;
    for (int c = nch; c < buf.getNumChannels(); ++c) buf.clear(c, 0, n);

    const int style = (int) raw("style");
    const int osIdx = juce::jlimit(0, kMaxOsOrder, (int) raw("os"));
    const bool autoGain = raw("autoGain") > 0.5f;

    if (osIdx != curOs)                            // oversampling changed: update latency + dry compensation
    {
        curOs = osIdx;
        os[(size_t) curOs]->reset();
        const int lat = juce::roundToInt(os[(size_t) curOs]->getLatencyInSamples());
        setLatencySamples(lat);
        dryDelay.reset();
        dryDelay.setDelay((float) lat);
        for (auto& s : shaper) s.reset();
        for (auto& d : dc) d.reset();
    }

    sIn.setTargetValue(raw("inGain"));   sDrive.setTargetValue(raw("drive"));
    sLevel.setTargetValue(raw("level")); sOut.setTargetValue(raw("outGain"));
    sMix.setTargetValue(raw("mix") * 0.01f);

    sHp.setTargetValue(juce::jlimit(20.f, 2000.f, raw("hpFreq")));
    sLp.setTargetValue(juce::jlimit(500.f, 20000.f, raw("lpFreq")));
    const float hpNow = sHp.skip(n), lpNow = sLp.skip(n);          // one smoothed cutoff per block
    const int filterStages = (int) raw("filterSlope") == 1 ? 2 : 1;
    const bool filterPre = raw("filterPre") > 0.5f;
    const float hpUse = hpNow > 21.f ? hpNow : 0.f;                // 0 = filter bypassed
    const float lpUse = lpNow < 19500.f ? lpNow : 0.f;

    float peakIn = 0.f;
    for (int i = 0; i < n; ++i)                    // per-sample smoothed gains at the base rate
    {
        const float dbDrive = sDrive.getNextValue();
        gIn[(size_t) i]    = juce::Decibels::decibelsToGain(sIn.getNextValue());
        gDrive[(size_t) i] = juce::Decibels::decibelsToGain(dbDrive);
        gComp[(size_t) i]  = autoGain ? juce::Decibels::decibelsToGain(-0.5f * dbDrive) : 1.f;   // heuristic, tuned in M3
        gLevel[(size_t) i] = juce::Decibels::decibelsToGain(sLevel.getNextValue());
        gOut[(size_t) i]   = juce::Decibels::decibelsToGain(sOut.getNextValue());
        gMix[(size_t) i]   = sMix.getNextValue();
    }

    for (int c = 0; c < nch; ++c)                  // input gain, capture the (delayed) dry signal
    {
        auto* d = buf.getWritePointer(c);
        auto* dry = dryBuf.getWritePointer(c);
        for (int i = 0; i < n; ++i)
        {
            d[i] *= gIn[(size_t) i];
            peakIn = juce::jmax(peakIn, std::abs(d[i]));
            dryDelay.pushSample(c, d[i]);
            dry[i] = dryDelay.popSample(c);
        }
    }

    if (filterPre) applyFilters(buf, nch, n, hpUse, lpUse, filterStages);      // wet only: the dry copy was taken above

    juce::dsp::AudioBlock<float> block(buf);
    auto sub = block.getSubsetChannelBlock(0, (size_t) nch).getSubBlock(0, (size_t) n);
    auto up = os[(size_t) curOs]->processSamplesUp(sub);
    const int factor = 1 << curOs;
    const float tapeA = std::exp(-2.0f * juce::MathConstants<float>::pi * 14000.f / (float) (sr * factor));

    for (int c = 0; c < nch; ++c)
    {
        auto* d = up.getChannelPointer((size_t) c);
        auto& sh = shaper[(size_t) c];
        auto& blk = dc[(size_t) c];
        float lp = tapeLp[(size_t) c];
        for (int j = 0; j < (int) up.getNumSamples(); ++j)
        {
            float y = sh.process(style, d[j] * gDrive[(size_t) (j / factor)]);
            if (style == sat::Tape) { lp = (1.f - tapeA) * y + tapeA * lp; y = lp; }   // soft HF roll-off
            d[j] = blk.process(y);
        }
        tapeLp[(size_t) c] = lp;
    }
    os[(size_t) curOs]->processSamplesDown(sub);
    if (! filterPre) applyFilters(buf, nch, n, hpUse, lpUse, filterStages);

    float peakOut = 0.f;
    for (int c = 0; c < nch; ++c)
    {
        auto* d = buf.getWritePointer(c);
        const auto* dry = dryBuf.getReadPointer(c);
        for (int i = 0; i < n; ++i)
        {
            const float wet = d[i] * gLevel[(size_t) i] * gComp[(size_t) i];
            d[i] = (dry[i] * (1.f - gMix[(size_t) i]) + wet * gMix[(size_t) i]) * gOut[(size_t) i];
            peakOut = juce::jmax(peakOut, std::abs(d[i]));
        }
    }
    meterIn.store(peakIn); meterOut.store(peakOut);
}

void LoxisatuProcessor::applyFilters(juce::AudioBuffer<float>& buf, int nch, int n, float hpHz, float lpHz, int stages)
{
    if (hpHz <= 0.f && lpHz <= 0.f) return;
    for (int ch = 0; ch < nch; ++ch)
    {
        for (int s = 0; s < stages; ++s)
        {
            if (hpHz > 0.f) hpF[(size_t) ch][(size_t) s].setCutoffFrequency(hpHz);
            if (lpHz > 0.f) lpF[(size_t) ch][(size_t) s].setCutoffFrequency(lpHz);
        }
        auto* d = buf.getWritePointer(ch);
        for (int i = 0; i < n; ++i)
        {
            float x = d[i];
            for (int s = 0; s < stages; ++s)
            {
                if (hpHz > 0.f) x = hpF[(size_t) ch][(size_t) s].processSample(0, x);
                if (lpHz > 0.f) x = lpF[(size_t) ch][(size_t) s].processSample(0, x);
            }
            d[i] = x;
        }
    }
}

juce::AudioProcessorEditor* LoxisatuProcessor::createEditor() { return new LoxisatuEditor(*this); }

void LoxisatuProcessor::getStateInformation(juce::MemoryBlock& d)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary(*xml, d);
}
void LoxisatuProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType())) apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LoxisatuProcessor(); }

