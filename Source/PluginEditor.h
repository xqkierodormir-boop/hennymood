#pragma once
#include "PluginProcessor.h"

// Estilo minimalista: negro, blanco y gris
class MinimalLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MinimalLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle,
                           juce::Slider&) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox&) override;

    juce::Font getComboBoxFont (juce::ComboBox&) override;
};

class HennyMoodAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit HennyMoodAudioProcessorEditor (HennyMoodAudioProcessor&);
    ~HennyMoodAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    HennyMoodAudioProcessor& processor;
    MinimalLookAndFeel lnf;

    juce::Slider mixSlider, tuneSlider;
    juce::ComboBox keyBox, scaleBox;
    juce::Label mixLabel, tuneLabel, keyLabel, scaleLabel;

    using SliderAttach = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttach  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<SliderAttach> mixAttach, tuneAttach;
    std::unique_ptr<ComboAttach> keyAttach, scaleAttach;

    void setupLabel (juce::Label&, const juce::String&);
    void setupKnob (juce::Slider&);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HennyMoodAudioProcessorEditor)
};
