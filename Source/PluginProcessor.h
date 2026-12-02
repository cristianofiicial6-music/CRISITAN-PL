#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <array>
#include <memory>
#include <vector>

class CristianPluginsAudioProcessor : public juce::AudioProcessor
{
public:
    CristianPluginsAudioProcessor();
    ~CristianPluginsAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "CristianPlugins"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> grMeter { 0.0f };   // gain reduction (dB, positive)

private:
    float param (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    void updateEq();

    using Filter = juce::dsp::IIR::Filter<float>;
    std::array<Filter, 2> lowF, midF, highF, dsBand;
    float lastLow = 1e9f, lastMid = 1e9f, lastHigh = 1e9f, lastMidFreq = -1.0f, lastDsFreq = -1.0f;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;

    // opto compressor state
    float compEnv = 0.0f, compSlow = 0.0f;
    // de-esser state
    float dsEnv = 0.0f;

    // gain ramps
    float lastIn = 1.0f, lastMakeup = 1.0f, lastOut = 1.0f;

    // dry path for global mix (latency compensated)
    std::array<std::vector<float>, 2> dryRing;
    int ringPos = 0, latency = 0;
    juce::AudioBuffer<float> dryBuffer;

    double sr = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CristianPluginsAudioProcessor)
};
