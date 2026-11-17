#pragma once
#include "MkgeeProcessor.h"

class MkgeeLook : public juce::LookAndFeel_V4
{
public:
    MkgeeLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

class MkgeeEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MkgeeEditor (MkgeeProcessor&);
    ~MkgeeEditor() override;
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
    struct Section { juce::String title; int first, count; juce::Rectangle<int> area; };

    MkgeeProcessor& proc;
    MkgeeLook look;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<Section> sections;
    juce::ComboBox presetBox;
    float grShown = 0.0f, outShown = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MkgeeEditor)
};
