#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    float readParam(juce::AudioProcessorValueTreeState& state, const char* id)
    {
        if (auto* p = state.getRawParameterValue(id))
            return p->load(std::memory_order_relaxed);
        return 0.0f;
    }
}

M7mdvoiceAudioProcessor::M7mdvoiceAudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "M7MDVOICE_STATE", createParameterLayout())
{
    for (auto& bin : spectrum) bin.store(0.0f);
}

juce::AudioProcessorValueTreeState::ParameterLayout M7mdvoiceAudioProcessor::createParameterLayout()
{
    using Float = juce::AudioParameterFloat;
    juce::AudioProcessorValueTreeState::ParameterLayout p;
    p.add(std::make_unique<juce::AudioParameterBool>("bypass", "Bypass", false));
    p.add(std::make_unique<Float>("input", "Input", juce::NormalisableRange<float>(-18.0f, 18.0f, 0.1f), 0.0f));
    p.add(std::make_unique<Float>("warmth", "Warmth", juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 28.0f));
    p.add(std::make_unique<Float>("clarity", "Clarity", juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 32.0f));
    p.add(std::make_unique<Float>("resonance", "Sony-style Resonance", juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 20.0f));
    p.add(std::make_unique<Float>("body", "Body", juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 22.0f));
    p.add(std::make_unique<Float>("compression", "Compression", juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 28.0f));
    p.add(std::make_unique<Float>("noise", "Noise Control", juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 12.0f));
    p.add(std::make_unique<Float>("mix", "Mix", juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));
    p.add(std::make_unique<Float>("output", "Output", juce::NormalisableRange<float>(-18.0f, 12.0f, 0.1f), 0.0f));
    return p;
}

void M7mdvoiceAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock,
                                  (juce::uint32) getTotalNumOutputChannels() };
    filters.prepare(spec);
    compressor.prepare(spec);
    limiter.prepare(spec);
    dryBuffer.setSize(getTotalNumOutputChannels(), samplesPerBlock);
    compressor.setAttack(15.0f);
    compressor.setRelease(120.0f);
    limiter.setThreshold(-1.0f);
    limiter.setRelease(100.0f);
    gateEnvelope.fill(0.0f);
    gateGain.fill(1.0f);
    fftRing.fill(0.0f);
    fftData.fill(0.0f);
    fftWrite = samplesSinceFFT = 0;
    updateDSP();
}

void M7mdvoiceAudioProcessor::releaseResources()
{
    filters.reset();
    compressor.reset();
    limiter.reset();
}

bool M7mdvoiceAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    return in == out && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void M7mdvoiceAudioProcessor::updateDSP()
{
    const float warmth = readParam(parameters, "warmth") / 100.0f;
    const float clarity = readParam(parameters, "clarity") / 100.0f;
    const float resonance = readParam(parameters, "resonance") / 100.0f;
    const float body = readParam(parameters, "body") / 100.0f;
    const float comp = readParam(parameters, "compression") / 100.0f;

    const float lowGain = juce::Decibels::decibelsToGain(-0.5f + warmth * 2.5f + body * 1.2f);
    const float presenceGain = juce::Decibels::decibelsToGain(clarity * 2.2f + resonance * 1.6f);

    filters.get<0>().coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 70.0f);
    filters.get<1>().coefficients = juce::dsp::IIR::Coefficients<float>::makeLowShelf(currentSampleRate, 170.0f, 0.8f, lowGain);
    filters.get<2>().coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
        currentSampleRate, 3900.0f, 0.9f, presenceGain);

    compressor.setThreshold(-9.0f - comp * 12.0f);
    compressor.setRatio(1.0f + comp * 2.5f);
}

void M7mdvoiceAudioProcessor::updateSpectrum(const juce::AudioBuffer<float>& buffer)
{
    const int channels = juce::jmax(1, getTotalNumInputChannels());
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        float mono = 0.0f;
        for (int ch = 0; ch < channels; ++ch)
            mono += buffer.getSample(ch, i);
        mono /= (float) channels;

        fftRing[(size_t) fftWrite] = mono;
        fftWrite = (fftWrite + 1) % 2048;
        ++samplesSinceFFT;

        if (samplesSinceFFT >= 512)
        {
            samplesSinceFFT = 0;
            for (int n = 0; n < 2048; ++n)
                fftData[(size_t) n] = fftRing[(size_t) ((fftWrite + n) % 2048)];
            window.multiplyWithWindowingTable(fftData.data(), 2048);
            fft.performFrequencyOnlyForwardTransform(fftData.data());

            for (int bin = 0; bin < 512; ++bin)
            {
                const float magnitude = juce::jlimit(0.0f, 1.0f, fftData[(size_t) bin] / 180.0f);
                const float old = spectrum[(size_t) bin].load(std::memory_order_relaxed);
                spectrum[(size_t) bin].store(old * 0.25f + magnitude * 0.75f, std::memory_order_relaxed);
            }
        }
    }
}

void M7mdvoiceAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int inChannels = getTotalNumInputChannels();
    const int outChannels = getTotalNumOutputChannels();
    for (int ch = inChannels; ch < outChannels; ++ch)
        buffer.clear(ch, 0, buffer.getNumSamples());

    updateSpectrum(buffer);

    const bool bypass = readParam(parameters, "bypass") > 0.5f;
    const float inputGain = juce::Decibels::decibelsToGain(readParam(parameters, "input"));
    const float outputGain = juce::Decibels::decibelsToGain(readParam(parameters, "output"));
    const float mix = readParam(parameters, "mix") / 100.0f;
    const float noise = readParam(parameters, "noise") / 100.0f;

    float inPeak = 0.0f;
    for (int ch = 0; ch < inChannels; ++ch)
        inPeak = juce::jmax(inPeak, buffer.getMagnitude(ch, 0, buffer.getNumSamples()));
    inputLevel.store(juce::jlimit(0.0f, 1.0f, inPeak), std::memory_order_relaxed);

    if (!bypass)
    {
        dryBuffer.makeCopyOf(buffer, true);
        for (int ch = 0; ch < outChannels; ++ch)
            buffer.applyGain(ch, 0, buffer.getNumSamples(), inputGain);

        updateDSP();
        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> context(block);
        filters.process(context);
        compressor.process(context);

        // Gentle downward expander: lowers quiet room noise between phrases.
        // This is not a neural denoiser; it avoids hard gating and preserves speech tails.
        if (noise > 0.001f)
        {
            const float threshold = juce::Decibels::decibelsToGain(-58.0f + noise * 22.0f);
            const float floorGain = juce::Decibels::decibelsToGain(-10.0f - noise * 14.0f);
            const float attack = std::exp(-1.0f / (0.004f * (float) currentSampleRate));
            const float release = std::exp(-1.0f / (0.085f * (float) currentSampleRate));
            for (int ch = 0; ch < outChannels; ++ch)
            {
                const int c = juce::jmin(ch, 1);
                auto* data = buffer.getWritePointer(ch);
                for (int n = 0; n < buffer.getNumSamples(); ++n)
                {
                    const float x = std::abs(data[n]);
                    const float coeff = x > gateEnvelope[(size_t)c] ? attack : release;
                    gateEnvelope[(size_t)c] = coeff * gateEnvelope[(size_t)c] + (1.0f - coeff) * x;
                    const float target = gateEnvelope[(size_t)c] < threshold ? floorGain : 1.0f;
                    const float smooth = target < gateGain[(size_t)c] ? 0.985f : 0.9985f;
                    gateGain[(size_t)c] = smooth * gateGain[(size_t)c] + (1.0f - smooth) * target;
                    data[n] *= gateGain[(size_t)c];
                }
            }
        }

        limiter.process(context);
        for (int ch = 0; ch < outChannels; ++ch)
        {
            auto* wet = buffer.getWritePointer(ch);
            const auto* dry = dryBuffer.getReadPointer(ch);
            for (int n = 0; n < buffer.getNumSamples(); ++n)
                wet[n] = (dry[n] * (1.0f - mix) + wet[n] * mix) * outputGain;
        }
    }

    float outPeak = 0.0f;
    for (int ch = 0; ch < outChannels; ++ch)
        outPeak = juce::jmax(outPeak, buffer.getMagnitude(ch, 0, buffer.getNumSamples()));
    outputLevel.store(juce::jlimit(0.0f, 1.0f, outPeak), std::memory_order_relaxed);
}

juce::AudioProcessorEditor* M7mdvoiceAudioProcessor::createEditor()
{
    return new M7mdvoiceAudioProcessorEditor(*this);
}

void M7mdvoiceAudioProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, dest);
}

void M7mdvoiceAudioProcessor::setStateInformation(const void* data, int size)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, size));
    if (xml != nullptr && xml->hasTagName(parameters.state.getType()))
        parameters.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new M7mdvoiceAudioProcessor();
}
