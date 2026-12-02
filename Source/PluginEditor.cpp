#include "PluginEditor.h"

namespace
{
    const juce::Colour accent   (0xff22b8ee);
    const juce::Colour darkKnob (0xff1b2a35);
    const juce::Colour textDark (0xff3b4650);
}

void CristianLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                            float startAngle, float endAngle, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float d = juce::jmin (b.getWidth(), b.getHeight());
    const auto c = b.getCentre();
    const float r = d * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    // soft drop shadow
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.fillEllipse (c.x - r + 1.5f, c.y - r + 3.0f, d, d);

    // silver outer ring
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x - r, c.y - r,
                                             juce::Colour (0xffaeb2b7), c.x + r, c.y + r, false));
    g.fillEllipse (c.x - r, c.y - r, d, d);

    // dark glossy body
    const float r2 = r * 0.86f;
    g.setGradientFill (juce::ColourGradient (darkKnob.brighter (0.25f), c.x, c.y - r2,
                                             darkKnob.darker (0.5f), c.x, c.y + r2, false));
    g.fillEllipse (c.x - r2, c.y - r2, r2 * 2.0f, r2 * 2.0f);

    // arc track + value
    const float ar = r * 0.74f;
    const float thick = juce::jmax (2.0f, r * 0.07f);
    juce::Path track;
    track.addCentredArc (c.x, c.y, ar, ar, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path val;
    val.addCentredArc (c.x, c.y, ar, ar, 0.0f, startAngle, angle, true);
    g.setColour (accent.withAlpha (0.35f));
    g.strokePath (val, juce::PathStrokeType (thick * 2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accent);
    g.strokePath (val, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // value text
    g.setColour (juce::Colours::white.withAlpha (0.92f));
    g.setFont (juce::Font (juce::FontOptions (juce::jmax (11.0f, r * 0.34f))));
    g.drawFittedText (s.getTextFromValue (s.getValue()),
                      juce::Rectangle<int> ((int) (c.x - r2 * 0.7f), (int) (c.y - r2 * 0.3f),
                                            (int) (r2 * 1.4f), (int) (r2 * 0.6f)),
                      juce::Justification::centred, 1);
}

void CristianLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& t, bool, bool)
{
    auto b = t.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = t.getToggleState();
    g.setColour (on ? accent : juce::Colour (0xffd5d8db));
    g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
    g.setColour (juce::Colours::black.withAlpha (0.2f));
    g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.0f);
    g.setColour (on ? juce::Colours::white : textDark);
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.drawText (on ? "LIMIT" : "COMPRESS", t.getLocalBounds(), juce::Justification::centred);
}

CristianPluginsAudioProcessorEditor::CristianPluginsAudioProcessorEditor (CristianPluginsAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    setSize (740, 500);

    addKnob (peak,   "peakRed",  "PEAK REDUCTION", 0);
    addKnob (low,    "lowGain",  "LOW",            1);
    addKnob (high,   "highGain", "HIGH",           1);
    addKnob (outG,   "outGain",  "OUT",            1);
    addKnob (inG,    "inGain",   "INPUT",          1);
    addKnob (midG,   "midGain",  "MID",            1);
    addKnob (midF,   "midFreq",  "MID FREQ",       0);
    addKnob (dsAmt,  "dsAmount", "DE-ESS",         0);
    addKnob (dsF,    "dsFreq",   "ESS FREQ",       0);
    addKnob (drive,  "drive",    "DRIVE",          0);
    addKnob (satMix, "satMix",   "SAT MIX",        0);
    addKnob (makeup, "makeup",   "GAIN",           0);
    addKnob (mix,    "mix",      "MIX",            0);

    addAndMakeVisible (limitBtn);
    limitAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "limitMode", limitBtn);

    startTimerHz (30);
}

CristianPluginsAudioProcessorEditor::~CristianPluginsAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void CristianPluginsAudioProcessorEditor::addKnob (Knob& k, const juce::String& id,
                                                   const juce::String& text, int decimals)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                                  juce::MathConstants<float>::pi * 2.8f, true);
    k.slider.setNumDecimalPlacesToDisplay (decimals);
    if (auto* prm = proc.apvts.getParameter (id)) k.slider.setDoubleClickReturnValue (true, (double) prm->convertFrom0to1 (prm->getDefaultValue()));
    addAndMakeVisible (k.slider);
    k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.slider);

    k.label.setText (text, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    k.label.setColour (juce::Label::textColourId, textDark);
    addAndMakeVisible (k.label);
}

void CristianPluginsAudioProcessorEditor::place (Knob& k, int x, int y, int size)
{
    k.slider.setBounds (x, y, size, size);
    k.label.setBounds (x - 15, y + size, size + 30, 18);
}

void CristianPluginsAudioProcessorEditor::resized()
{
    place (peak, 275, 60, 190);
    place (low,  130, 125, 100);
    place (high, 510, 125, 100);
    limitBtn.setBounds (320, 292, 100, 24);

    meterArea = { 652, 45, 36, 170 };
    place (outG, 646, 232, 48);

    int x = 22;
    const int y = 362, size = 52, step = 70;
    for (auto* k : { &inG, &midG, &midF, &dsAmt, &dsF, &drive, &satMix, &makeup, &mix })
    {
        place (*k, x + 9, y, size);
        x += step;
    }
}

void CristianPluginsAudioProcessorEditor::timerCallback()
{
    const float target = proc.grMeter.load();
    grDisplay += (target - grDisplay) * (target > grDisplay ? 0.6f : 0.12f);
    repaint (meterArea.expanded (30, 10));
}

void CristianPluginsAudioProcessorEditor::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds();
    auto top = bounds.removeFromTop (338);

    // silver main panel
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f3f4), 0.0f, 0.0f,
                                             juce::Colour (0xffd3d5d8), 0.0f, (float) top.getHeight(), false));
    g.fillRect (top);

    // lower control bar
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe4e5e7), 0.0f, 338.0f,
                                             juce::Colour (0xffc9ccd0), 0.0f, (float) getHeight(), false));
    g.fillRect (bounds);
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.drawHorizontalLine (338, 0.0f, (float) getWidth());
    g.setColour (juce::Colours::white.withAlpha (0.7f));
    g.drawHorizontalLine (339, 0.0f, (float) getWidth());

    // title
    g.setColour (textDark);
    g.setFont (juce::Font (juce::FontOptions (28.0f)));
    g.drawText ("Cristian", 24, 14, 110, 34, juce::Justification::centredLeft);
    g.setColour (accent);
    g.fillRect (126, 20, 2, 24);
    g.setColour (textDark.withAlpha (0.75f));
    g.setFont (juce::Font (juce::FontOptions (28.0f, juce::Font::bold)));
    g.drawText ("Plugins", 136, 14, 130, 34, juce::Justification::centredLeft);
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.setColour (textDark.withAlpha (0.6f));
    g.drawText ("OPTO LEVELER  |  DE-ESSER  |  EQ  |  SATURATION", 26, 48, 380, 16, juce::Justification::centredLeft);

    // section dividers
    g.setColour (juce::Colours::black.withAlpha (0.12f));
    g.drawVerticalLine (620, 30.0f, 320.0f);

    // gain reduction meter
    auto m = meterArea.toFloat();
    g.setColour (juce::Colour (0xff1b2a35));
    g.fillRoundedRectangle (m, 6.0f);
    const float grNorm = juce::jlimit (0.0f, 1.0f, grDisplay / 20.0f);
    auto fill = m.reduced (4.0f);
    fill = fill.withHeight (fill.getHeight() * grNorm);
    g.setColour (juce::Colour (0xffe0364a));
    g.fillRoundedRectangle (fill, 3.0f);
    g.setColour (textDark);
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.drawText ("GR", meterArea.getX() - 10, meterArea.getBottom() + 2, 56, 16, juce::Justification::centred);
    g.setColour (juce::Colours::white.withAlpha (0.9f));
    g.drawText (juce::String (-grDisplay, 1), meterArea.reduced (2, 0).withHeight (18),
                juce::Justification::centred);
}
