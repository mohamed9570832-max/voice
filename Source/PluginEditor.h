#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class M7mdvoiceAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                             private juce::Timer
{
public:
    explicit M7mdvoiceAudioProcessorEditor(M7mdvoiceAudioProcessor&);
    ~M7mdvoiceAudioProcessorEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    class Skin final : public juce::LookAndFeel_V4
    {
    public:
        void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    };
    M7mdvoiceAudioProcessor& processor;
    Skin skin;
    juce::Label brand, subtitle, status, inText, outText;
    juce::Slider warmth, clarity, resonance, body, compression, noise, mix, input, output;
    juce::TextButton bypass { "BYPASS" }, reset { "RESET" };
    double inValue = 0.0, outValue = 0.0;
    juce::ProgressBar inMeter, outMeter;

    using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Attachment> aWarmth, aClarity, aResonance, aBody, aCompression, aNoise, aMix, aInput, aOutput;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> aBypass;

    void setupSlider(juce::Slider&, const juce::String&, const juce::String&);
    void timerCallback() override;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(M7mdvoiceAudioProcessorEditor)
};
