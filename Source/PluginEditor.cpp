#include "PluginEditor.h"

namespace
{
    const juce::Colour bg { 0xff0a0e16 }, panel { 0xff151e2b }, edge { 0xff29374b };
    const juce::Colour purple { 0xff9a83ff }, cyan { 0xff57d9d0 }, muted { 0xff8d9bb0 };
}

void M7mdvoiceAudioProcessorEditor::Skin::drawRotarySlider(
    juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
{
    auto area = juce::Rectangle<float>((float)x, (float)y, (float)w, (float)h).reduced(7.0f);
    const float d = juce::jmin(area.getWidth(), area.getHeight()) - 12.0f;
    auto r = area.withSizeKeepingCentre(d, d);
    auto c = r.getCentre();
    const float radius = d * 0.5f;
    juce::Path base, active;
    base.addCentredArc(c.x, c.y, radius, radius, 0.0f, start, end, true);
    active.addCentredArc(c.x, c.y, radius, radius, 0.0f, start, start + pos * (end - start), true);
    g.setColour(edge);
    g.strokePath(base, juce::PathStrokeType(5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(purple);
    g.strokePath(active, juce::PathStrokeType(5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(juce::Colour(0xff202b3c));
    g.fillEllipse(r.reduced(9.0f));
    const float a = start + pos * (end - start);
    g.setColour(cyan);
    g.drawLine(c.x, c.y, c.x + std::cos(a) * (radius - 15.0f),
               c.y + std::sin(a) * (radius - 15.0f), 2.6f);
    g.setColour(juce::Colours::white.withAlpha(0.7f));
    g.fillEllipse(c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
}

M7mdvoiceAudioProcessorEditor::M7mdvoiceAudioProcessorEditor(M7mdvoiceAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p), inMeter(inValue), outMeter(outValue)
{
    setLookAndFeel(&skin);
    setSize(900, 680);

    brand.setText("m7mdvoice", juce::dontSendNotification);
    brand.setFont(juce::Font(juce::FontOptions(32.0f, juce::Font::bold)));
    brand.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(brand);

    subtitle.setText("V2  /  NATURAL VOICE ENGINE  /  VST3", juce::dontSendNotification);
    subtitle.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    subtitle.setColour(juce::Label::textColourId, muted);
    addAndMakeVisible(subtitle);

    setupSlider(input, "INPUT", " dB"); setupSlider(output, "OUTPUT", " dB");
    setupSlider(warmth, "WARMTH", "%"); setupSlider(body, "BODY", "%");
    setupSlider(clarity, "CLARITY", "%"); setupSlider(resonance, "RESONANCE", "%");
    setupSlider(compression, "COMPRESS", "%"); setupSlider(noise, "NOISE CONTROL", "%");
    setupSlider(mix, "MIX", "%");

    auto& state = processor.parameters;
    aInput = std::make_unique<Attachment>(state, "input", input);
    aOutput = std::make_unique<Attachment>(state, "output", output);
    aWarmth = std::make_unique<Attachment>(state, "warmth", warmth);
    aBody = std::make_unique<Attachment>(state, "body", body);
    aClarity = std::make_unique<Attachment>(state, "clarity", clarity);
    aResonance = std::make_unique<Attachment>(state, "resonance", resonance);
    aCompression = std::make_unique<Attachment>(state, "compression", compression);
    aNoise = std::make_unique<Attachment>(state, "noise", noise);
    aMix = std::make_unique<Attachment>(state, "mix", mix);

    bypass.setClickingTogglesState(true);
    bypass.setColour(juce::TextButton::buttonColourId, panel);
    bypass.setColour(juce::TextButton::textColourOffId, cyan);
    addAndMakeVisible(bypass);
    aBypass = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(state, "bypass", bypass);

    reset.setColour(juce::TextButton::buttonColourId, panel);
    reset.setColour(juce::TextButton::textColourOffId, muted);
    reset.onClick = [this]
    {
        const std::pair<const char*, float> defaults[] = {
            {"input", 0.5f}, {"output", 0.6f}, {"warmth", 0.28f}, {"body", 0.22f},
            {"clarity", 0.32f}, {"resonance", 0.20f}, {"compression", 0.28f},
            {"noise", 0.12f}, {"mix", 1.0f}
        };
        for (auto item : defaults)
            processor.parameters.getParameter(item.first)->setValueNotifyingHost(item.second);
    };
    addAndMakeVisible(reset);

    for (auto* label : { &status, &inText, &outText })
    {
        label->setColour(juce::Label::textColourId, muted);
        label->setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
        addAndMakeVisible(*label);
    }
    status.setText("READY  •  NATURAL PROFILE", juce::dontSendNotification);
    inText.setText("IN", juce::dontSendNotification);
    outText.setText("OUT", juce::dontSendNotification);
    addAndMakeVisible(inMeter); addAndMakeVisible(outMeter);
    startTimerHz(30);
}

M7mdvoiceAudioProcessorEditor::~M7mdvoiceAudioProcessorEditor()
{
    setLookAndFeel(nullptr);
}

void M7mdvoiceAudioProcessorEditor::setupSlider(juce::Slider& s, const juce::String& title, const juce::String& suffix)
{
    s.setName(title);
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 76, 20);
    s.setTextValueSuffix(suffix);
    s.setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
    s.setColour(juce::Slider::textBoxBackgroundColourId, panel);
    s.setColour(juce::Slider::textBoxOutlineColourId, edge);
    addAndMakeVisible(s);
}

void M7mdvoiceAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(bg);
    g.setColour(panel);
    g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(14.0f), 20.0f);
    g.setColour(purple.withAlpha(0.10f));
    g.fillEllipse(700.0f, -100.0f, 270.0f, 230.0f);

    g.setColour(edge);
    g.drawLine(30.0f, 105.0f, 870.0f, 105.0f, 1.0f);

    // Live spectrum panel
    g.setColour(juce::Colour(0xff101722));
    g.fillRoundedRectangle(32.0f, 124.0f, 836.0f, 165.0f, 13.0f);
    g.setColour(edge);
    g.drawRoundedRectangle(32.0f, 124.0f, 836.0f, 165.0f, 13.0f, 1.0f);
    g.setColour(muted);
    g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    g.drawText("LIVE SPECTRUM  /  INPUT SIGNAL", 50, 135, 260, 16, juce::Justification::left);

    juce::Path spectrumPath;
    for (int x = 0; x < 780; ++x)
    {
        const int bin = juce::jlimit(0, 511, (int)(std::pow((double)x / 779.0, 2.0) * 511.0));
        const float v = processor.getSpectrumValue(bin);
        const float y = 270.0f - juce::jlimit(0.0f, 1.0f, v * 4.0f) * 105.0f;
        if (x == 0) spectrumPath.startNewSubPath(50.0f + (float)x, y);
        else spectrumPath.lineTo(50.0f + (float)x, y);
    }
    g.setColour(purple.withAlpha(0.18f));
    juce::Path fill = spectrumPath;
    fill.lineTo(830.0f, 274.0f);
    fill.lineTo(50.0f, 274.0f);
    fill.closeSubPath();
    g.fillPath(fill);
    g.setColour(cyan);
    g.strokePath(spectrumPath, juce::PathStrokeType(2.0f));

    g.setColour(juce::Colour(0xff202b3b));
    g.fillRoundedRectangle(32.0f, 310.0f, 836.0f, 292.0f, 14.0f);
    g.setColour(edge);
    g.drawRoundedRectangle(juce::Rectangle<float>(32.0f, 310.0f, 836.0f, 292.0f), 14.0f, 1.0f);
    g.setColour(muted);
    g.drawText("VOICE CHARACTER", 50, 322, 200, 18, juce::Justification::left);
    g.setColour(edge);
    g.drawLine(50.0f, 348.0f, 850.0f, 348.0f, 1.0f);

    g.setColour(muted);
    g.setFont(juce::Font(juce::FontOptions(10.0f)));
    g.drawText("m7mdvoice  /  Natural presence, controlled resonance.", 34, 642, 600, 18, juce::Justification::left);
}

void M7mdvoiceAudioProcessorEditor::resized()
{
    brand.setBounds(34, 20, 280, 42);
    subtitle.setBounds(36, 63, 360, 20);
    bypass.setBounds(690, 31, 82, 30);
    reset.setBounds(780, 31, 78, 30);

    input.setBounds(52, 160, 115, 112);
    output.setBounds(180, 160, 115, 112);

    juce::Slider* controls[] = { &warmth, &body, &clarity, &resonance, &compression, &noise, &mix };
    const int x0 = 42, width = 112, gap = 8;
    for (int i = 0; i < 7; ++i)
        controls[i]->setBounds(x0 + i * (width + gap), 372, width, 185);

    inText.setBounds(500, 610, 25, 18);
    inMeter.setBounds(526, 610, 120, 18);
    outText.setBounds(664, 610, 30, 18);
    outMeter.setBounds(695, 610, 150, 18);
    status.setBounds(34, 612, 300, 18);
}

void M7mdvoiceAudioProcessorEditor::timerCallback()
{
    inValue = processor.inputLevel.load(std::memory_order_relaxed);
    outValue = processor.outputLevel.load(std::memory_order_relaxed);
    inMeter.repaint();
    outMeter.repaint();
    repaint(32, 124, 836, 165);
}
