#pragma once
#include <JuceHeader.h>
#include <array>

class M7mdvoiceAudioProcessor final : public juce::AudioProcessor
{
public:
    M7mdvoiceAudioProcessor();
    ~M7mdvoiceAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    float getSpectrumValue(int index) const noexcept
    {
        return spectrum[(size_t) juce::jlimit(0, 511, index)].load(std::memory_order_relaxed);
    }

    juce::AudioProcessorValueTreeState parameters;
    std::atomic<float> inputLevel { 0.0f }, outputLevel { 0.0f };

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    juce::dsp::ProcessorChain<juce::dsp::IIR::Filter<float>,
                              juce::dsp::IIR::Filter<float>,
                              juce::dsp::IIR::Filter<float>> filters;
    juce::dsp::Compressor<float> compressor;
    juce::dsp::Limiter<float> limiter;
    juce::AudioBuffer<float> dryBuffer;
    double currentSampleRate = 44100.0;

    // FFT visualiser: audio thread writes atomic bins; editor reads without locking.
    juce::dsp::FFT fft { 11 };
    juce::dsp::WindowingFunction<float> window { 2048, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, 4096> fftData {};
    std::array<float, 2048> fftRing {};
    std::array<std::atomic<float>, 512> spectrum {};
    int fftWrite = 0;
    int samplesSinceFFT = 0;

    std::array<float, 2> gateEnvelope {};
    std::array<float, 2> gateGain { 1.0f, 1.0f };

    void updateDSP();
    void updateSpectrum(const juce::AudioBuffer<float>&);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(M7mdvoiceAudioProcessor)
};
