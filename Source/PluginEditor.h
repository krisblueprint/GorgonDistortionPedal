#pragma once
#include "PluginProcessor.h"

class GorgonLook : public juce::LookAndFeel_V4
{
public:
    GorgonLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
};

// Draaiknop met naam; tijdens het draaien staat de waarde op de plaats van de naam.
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& name, bool bipolar);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    juce::String title;
    juce::Slider slider;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

// Schuifschakelaar met twee standen
class Toggle : public juce::Component
{
public:
    Toggle (juce::RangedAudioParameter&, const juce::String& a, const juce::String& b);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::String labels[2];
    bool on = false;
    juce::ParameterAttachment attachment;
};

class Footswitch : public juce::Component
{
public:
    explicit Footswitch (juce::RangedAudioParameter&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    bool bypassed = false;
    juce::ParameterAttachment attachment;
};

class GorgonEditor : public juce::AudioProcessorEditor
{
public:
    explicit GorgonEditor (GorgonProcessor&);
    ~GorgonEditor() override;
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    struct Panel : juce::Component { void paint (juce::Graphics&) override; };
    void loadPreset (int);

    GorgonProcessor& proc;
    GorgonLook look;
    Panel panel;
    Knob gain, level, cut, blend, gate, low, grind, mid, midFreq, presence;
    Toggle mode, polarity, loop;
    Footswitch foot;
    juce::ComboBox presets;
};
