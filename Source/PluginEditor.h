#pragma once
#include "PluginProcessor.h"

// Look & feel inspired by modern light-panel plugins: silver panel, dark glossy knobs, cyan arcs
class CristianLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
};

class CristianPluginsAudioProcessorEditor : public juce::AudioProcessorEditor,
                                            private juce::Timer
{
public:
    explicit CristianPluginsAudioProcessorEditor (CristianPluginsAudioProcessor&);
    ~CristianPluginsAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    void addKnob (Knob&, const juce::String& id, const juce::String& text, int decimals);
    void place (Knob&, int x, int y, int size);

    CristianPluginsAudioProcessor& proc;
    CristianLookAndFeel laf;

    Knob peak, low, high, outG, inG, midG, midF, dsAmt, dsF, drive, satMix, makeup, mix;
    juce::ToggleButton limitBtn { "LIMIT" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> limitAtt;

    float grDisplay = 0.0f;
    juce::Rectangle<int> meterArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CristianPluginsAudioProcessorEditor)
};
