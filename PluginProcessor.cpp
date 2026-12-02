#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout CristianPluginsAudioProcessor::createLayout()
{
    using F = juce::AudioParameterFloat;
    using R = juce::NormalisableRange<float>;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    p.push_back (std::make_unique<F> ("inGain",   "Input",           R (-12.f, 12.f, 0.1f), 0.f));
    p.push_back (std::make_unique<F> ("lowGain",  "Low",             R (-12.f, 12.f, 0.1f), 0.f));
    p.push_back (std::make_unique<F> ("midGain",  "Mid",             R (-12.f, 12.f, 0.1f), 0.f));
    p.push_back (std::make_unique<F> ("midFreq",  "Mid Freq",        R (300.f, 4000.f, 1.f, 0.4f), 1500.f));
    p.push_back (std::make_unique<F> ("highGain", "High",            R (-12.f, 12.f, 0.1f), 0.f));
    p.push_back (std::make_unique<F> ("dsAmount", "De-Ess",          R (0.f, 100.f, 0.1f), 0.f));
    p.push_back (std::make_unique<F> ("dsFreq",   "De-Ess Freq",     R (3000.f, 10000.f, 1.f, 0.5f), 6500.f));
    p.push_back (std::make_unique<F> ("peakRed",  "Peak Reduction",  R (0.f, 100.f, 0.1f), 40.f));
    p.push_back (std::make_unique<F> ("makeup",   "Gain",            R (0.f, 100.f, 0.1f), 30.f));
    p.push_back (std::make_unique<juce::AudioParameterBool> ("limitMode", "Limit", false));
    p.push_back (std::make_unique<F> ("drive",    "Drive",           R (0.f, 100.f, 0.1f), 0.f));
    p.push_back (std::make_unique<F> ("satMix",   "Sat Mix",         R (0.f, 100.f, 0.1f), 100.f));
    p.push_back (std::make_unique<F> ("outGain",  "Output",          R (-12.f, 12.f, 0.1f), 0.f));
    p.push_back (std::make_unique<F> ("mix",      "Mix",             R (0.f, 100.f, 0.1f), 100.f));
    return { p.begin(), p.end() };
}

CristianPluginsAudioProcessor::CristianPluginsAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

bool CristianPluginsAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    const auto out = l.getMainOutputChannelSet();
    return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void CristianPluginsAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;

    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
        2, 1, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
    oversampler->initProcessing ((size_t) samplesPerBlock);
    oversampler->reset();
    latency = (int) std::ceil (oversampler->getLatencyInSamples());
    setLatencySamples (latency);

    for (auto& r : dryRing) r.assign (8192, 0.0f);
    ringPos = 0;
    dryBuffer.setSize (2, juce::jmax (samplesPerBlock, 1));

    for (size_t c = 0; c < 2; ++c) { lowF[c].reset(); midF[c].reset(); highF[c].reset(); dsBand[c].reset(); }
    lastMidFreq = lastDsFreq = -1.0f;
    lastLow = lastMid = lastHigh = 1e9f;
    compEnv = compSlow = dsEnv = 0.0f;
    lastIn = juce::Decibels::decibelsToGain (param ("inGain"));
    lastOut = juce::Decibels::decibelsToGain (param ("outGain"));
    lastMakeup = juce::Decibels::decibelsToGain (param ("makeup") * 0.3f);
    updateEq();
}

void CristianPluginsAudioProcessor::updateEq()
{
    const float lg = param ("lowGain"), mg = param ("midGain"), hg = param ("highGain");
    const float mf = param ("midFreq"), df = param ("dsFreq");
    using C = juce::dsp::IIR::Coefficients<float>;

    if (lg != lastLow)
    {
        auto c = C::makeLowShelf (sr, 150.0, 0.7f, juce::Decibels::decibelsToGain (lg));
        for (auto& f : lowF) f.coefficients = c;
        lastLow = lg;
    }
    if (mg != lastMid || mf != lastMidFreq)
    {
        auto c = C::makePeakFilter (sr, mf, 0.8f, juce::Decibels::decibelsToGain (mg));
        for (auto& f : midF) f.coefficients = c;
        lastMid = mg; lastMidFreq = mf;
    }
    if (hg != lastHigh)
    {
        auto c = C::makeHighShelf (sr, 8000.0, 0.7f, juce::Decibels::decibelsToGain (hg));
        for (auto& f : highF) f.coefficients = c;
        lastHigh = hg;
    }
    if (df != lastDsFreq)
    {
        auto c = C::makeBandPass (sr, df, 1.2f);
        for (auto& f : dsBand) f.coefficients = c;
        lastDsFreq = df;
    }
}

void CristianPluginsAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int nCh = juce::jmin (buffer.getNumChannels(), 2);
    if (nCh == 0 || n == 0) return;
    for (int c = nCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);

    if (dryBuffer.getNumSamples() < n) dryBuffer.setSize (2, n, false, false, true);

    // ---- dry path (latency compensated) ----
    const int ringSize = (int) dryRing[0].size();
    {
        int pos = ringPos;
        for (int i = 0; i < n; ++i)
        {
            const int rd = (pos - latency + ringSize) % ringSize;
            for (int c = 0; c < nCh; ++c)
            {
                dryRing[(size_t) c][(size_t) pos] = buffer.getSample (c, i);
                dryBuffer.setSample (c, i, dryRing[(size_t) c][(size_t) rd]);
            }
            pos = (pos + 1) % ringSize;
        }
        ringPos = pos;
    }

    // ---- input gain ----
    const float inG = juce::Decibels::decibelsToGain (param ("inGain"));
    buffer.applyGainRamp (0, n, lastIn, inG);
    lastIn = inG;

    // ---- EQ ----
    updateEq();
    for (int c = 0; c < nCh; ++c)
    {
        auto* d = buffer.getWritePointer (c);
        for (int i = 0; i < n; ++i)
        {
            float x = d[i];
            x = lowF[(size_t) c].processSample (x);
            x = midF[(size_t) c].processSample (x);
            x = highF[(size_t) c].processSample (x);
            d[i] = x;
        }
    }

    // ---- De-esser (dynamic band subtraction, linked stereo) ----
    const float dsAmt = param ("dsAmount") * 0.01f;
    if (dsAmt > 0.001f)
    {
        const float thr = -4.0f - dsAmt * 36.0f;         // dB
        const float aA = 1.0f - std::exp (-1.0f / (0.001f * (float) sr));
        const float aR = 1.0f - std::exp (-1.0f / (0.040f * (float) sr));
        std::array<float*, 2> ptr { buffer.getWritePointer (0), nCh > 1 ? buffer.getWritePointer (1) : nullptr };

        for (int i = 0; i < n; ++i)
        {
            float band[2] { 0.f, 0.f };
            float peak = 0.f;
            for (int c = 0; c < nCh; ++c)
            {
                band[c] = dsBand[(size_t) c].processSample (ptr[(size_t) c][i]);
                peak = juce::jmax (peak, std::abs (band[c]));
            }
            dsEnv += (peak - dsEnv) * (peak > dsEnv ? aA : aR);
            const float envDb = dsEnv > 1e-6f ? 20.0f * std::log10 (dsEnv) : -120.0f;
            const float over = envDb - thr;
            const float redDb = over > 0.f ? juce::jmin (0.75f * over, 15.0f) : 0.f;
            const float g = juce::Decibels::decibelsToGain (-redDb);
            for (int c = 0; c < nCh; ++c)
                ptr[(size_t) c][i] -= band[c] * (1.0f - g);
        }
    }

    // ---- CLA-2A style opto compressor / limiter ----
    const float peakRed = param ("peakRed") * 0.01f;
    const bool limit = param ("limitMode") > 0.5f;
    const float thresh = -peakRed * 40.0f;               // dB
    const float ratio = limit ? 12.0f : 3.0f;
    const float knee = 10.0f;
    const float attCoef = 1.0f - std::exp (-1.0f / (0.010f * (float) sr));
    const float slowCoef = 1.0f - std::exp (-1.0f / (0.8f * (float) sr));
    // program-dependent release: fast (~60ms) after short hits, up to ~1.5 s after sustained reduction
    const float relTau = 0.06f + juce::jlimit (0.0f, 1.0f, compSlow / 10.0f) * 1.4f;
    const float relCoef = 1.0f - std::exp (-1.0f / (relTau * (float) sr));

    float maxGr = 0.0f;
    if (peakRed > 0.0005f)
    {
        for (int i = 0; i < n; ++i)
        {
            float lvl = 0.0f;
            for (int c = 0; c < nCh; ++c) lvl = juce::jmax (lvl, std::abs (buffer.getSample (c, i)));
            const float lvlDb = lvl > 1e-6f ? 20.0f * std::log10 (lvl) : -120.0f;
            const float over = lvlDb - thresh;
            float target = 0.0f;
            if (2.0f * over < -knee)            target = 0.0f;
            else if (2.0f * std::abs (over) <= knee)
            {
                const float t = over + knee * 0.5f;
                target = (1.0f - 1.0f / ratio) * t * t / (2.0f * knee);
            }
            else                                target = (1.0f - 1.0f / ratio) * over;

            compEnv += (target - compEnv) * (target > compEnv ? attCoef : relCoef);
            compSlow += (compEnv - compSlow) * slowCoef;
            maxGr = juce::jmax (maxGr, compEnv);

            const float g = juce::Decibels::decibelsToGain (-compEnv);
            for (int c = 0; c < nCh; ++c) buffer.getWritePointer (c)[i] *= g;
        }
    }
    else
    {
        compEnv = compSlow = 0.0f;
    }
    grMeter.store (maxGr);

    // ---- makeup gain (0..100 -> 0..30 dB) ----
    const float mk = juce::Decibels::decibelsToGain (param ("makeup") * 0.3f);
    buffer.applyGainRamp (0, n, lastMakeup, mk);
    lastMakeup = mk;

    // ---- Saturation (2x oversampled tanh with slight asymmetry) ----
    const float drive = param ("drive") * 0.01f;
    const float satMix = param ("satMix") * 0.01f;
    {
        juce::dsp::AudioBlock<float> block (buffer);
        auto sub = block.getSubsetChannelBlock (0, (size_t) nCh);
        auto up = oversampler->processSamplesUp (sub);
        if (drive > 0.001f)
        {
            const float pre = 1.0f + drive * 9.0f;
            const float bias = 0.12f * drive;
            const float norm = 1.0f / std::tanh (pre);
            const float biasOff = std::tanh (bias);
            for (size_t c = 0; c < up.getNumChannels(); ++c)
            {
                auto* d = up.getChannelPointer (c);
                for (size_t i = 0; i < up.getNumSamples(); ++i)
                {
                    const float dry = d[i];
                    const float wet = (std::tanh (dry * pre + bias) - biasOff) * norm;
                    d[i] = dry + (wet - dry) * satMix;
                }
            }
        }
        oversampler->processSamplesDown (sub);
    }

    // ---- output gain ----
    const float outG = juce::Decibels::decibelsToGain (param ("outGain"));
    buffer.applyGainRamp (0, n, lastOut, outG);
    lastOut = outG;

    // ---- global dry/wet mix ----
    const float mix = param ("mix") * 0.01f;
    if (mix < 0.999f)
    {
        for (int c = 0; c < nCh; ++c)
        {
            auto* w = buffer.getWritePointer (c);
            auto* d = dryBuffer.getReadPointer (c);
            for (int i = 0; i < n; ++i) w[i] = d[i] * (1.0f - mix) + w[i] * mix;
        }
    }
}

juce::AudioProcessorEditor* CristianPluginsAudioProcessor::createEditor()
{
    return new CristianPluginsAudioProcessorEditor (*this);
}

void CristianPluginsAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void CristianPluginsAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CristianPluginsAudioProcessor();
}
