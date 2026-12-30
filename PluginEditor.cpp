#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace
{
    const char* kNoteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    inline float hzToMidiSafe(float hz) noexcept
    {
        return (hz > 20.0f) ? (69.0f + 12.0f * std::log2(hz / 440.0f)) : 0.0f;
    }
}

AetherTuneAudioProcessorEditor::AetherTuneAudioProcessorEditor(AetherTuneAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setLookAndFeel(&sigilLookAndFeel);
    setSize(760, 480);

    auto configureKnob = [this](juce::Slider& slider, juce::Label& label, const juce::String& name)
    {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 78, 22);
        slider.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xff23121e));
        slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0x33ffffff));
        slider.setTextValueSuffix(" %");
        addAndMakeVisible(slider);

        label.setText(name, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centred);
        label.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
        label.setColour(juce::Label::textColourId, juce::Colour(0xff261320));
        addAndMakeVisible(label);
    };

    configureKnob(speedSlider, speedLabel, "SPEED");
    configureKnob(humanizerSlider, humanizerLabel, "HUMANIZER");
    configureKnob(vibratoSlider, vibratoLabel, "VIBRATO");

    presetBox.addItemList({ "Low Male", "Tenor", "Alto Tenor", "Alto", "Soprano", "Wide Vocal" }, 1);
    rootBox.addItemList({ "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 1);
    scaleBox.addItemList({ "Chromatic", "Major", "Minor", "Pent. Minor", "Harm. Minor" }, 1);

    addAndMakeVisible(presetBox);
    addAndMakeVisible(rootBox);
    addAndMakeVisible(scaleBox);

    bypassButton.setColour(juce::ToggleButton::textColourId, juce::Colour(0xff261320));
    bypassButton.setColour(juce::ToggleButton::tickColourId, juce::Colour(0xffd94d8c));
    addAndMakeVisible(bypassButton);

    speedAttach     = std::make_unique<SliderAttachment>(audioProcessor.apvts, "speed", speedSlider);
    humanizerAttach = std::make_unique<SliderAttachment>(audioProcessor.apvts, "humanizer", humanizerSlider);
    vibratoAttach   = std::make_unique<SliderAttachment>(audioProcessor.apvts, "vibrato", vibratoSlider);
    presetAttach    = std::make_unique<ComboAttachment>(audioProcessor.apvts, "preset", presetBox);
    rootAttach      = std::make_unique<ComboAttachment>(audioProcessor.apvts, "root", rootBox);
    scaleAttach     = std::make_unique<ComboAttachment>(audioProcessor.apvts, "scale", scaleBox);
    bypassAttach    = std::make_unique<ButtonAttachment>(audioProcessor.apvts, "bypass", bypassButton);

    startTimerHz(30);
}

AetherTuneAudioProcessorEditor::~AetherTuneAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void AetherTuneAudioProcessorEditor::timerCallback()
{
    const bool voiced = audioProcessor.uiVoiced.load(std::memory_order_relaxed);
    const float inHz  = audioProcessor.uiInputHz.load(std::memory_order_relaxed);
    const float outHz = audioProcessor.uiOutputHz.load(std::memory_order_relaxed);

    inMidiHistory[historyHead]  = voiced ? hzToMidiSafe(inHz) : 0.0f;
    outMidiHistory[historyHead] = voiced ? hzToMidiSafe(outHz) : 0.0f;
    historyHead = (historyHead + 1) % kHistorySize;

    isVoiced = voiced;
    currentMidi = audioProcessor.uiTargetMidi.load(std::memory_order_relaxed);
    currentCents = audioProcessor.uiCentsOffset.load(std::memory_order_relaxed);

    repaint();
}

void AetherTuneAudioProcessorEditor::drawCyberSigils(juce::Graphics& g, juce::Rectangle<float> b) const
{
    g.setColour(juce::Colour(0x66401e33));
    const float cx = b.getCentreX();

    // Symmetric cyber-sigilism spire arcs in corners
    for (int side = -1; side <= 1; side += 2)
    {
        const float s = static_cast<float>(side);
        juce::Path wing;
        wing.startNewSubPath(cx + s * 115.0f, 34.0f);
        wing.quadraticTo(cx + s * 220.0f, 16.0f, cx + s * 320.0f, 52.0f);
        wing.quadraticTo(cx + s * 250.0f, 34.0f, cx + s * 165.0f, 44.0f);
        wing.closeSubPath();
        g.fillPath(wing);

        juce::Path thorn;
        thorn.startNewSubPath(cx + s * 340.0f, b.getBottom() - 28.0f);
        thorn.quadraticTo(cx + s * 280.0f, b.getBottom() - 48.0f, cx + s * 210.0f, b.getBottom() - 22.0f);
        thorn.quadraticTo(cx + s * 270.0f, b.getBottom() - 32.0f, cx + s * 340.0f, b.getBottom() - 28.0f);
        g.fillPath(thorn);
    }

    // Center diamond crest
    juce::Path diamond;
    diamond.addQuadrilateral(cx, 18.0f, cx + 10.0f, 32.0f, cx, 46.0f, cx - 10.0f, 32.0f);
    g.setColour(juce::Colour(0xff2b1423));
    g.fillPath(diamond);
}

void AetherTuneAudioProcessorEditor::drawPitchScope(juce::Graphics& g, juce::Rectangle<float> scope) const
{
    g.setColour(juce::Colour(0xff140d17));
    g.fillRoundedRectangle(scope, 10.0f);
    g.setColour(juce::Colour(0x55f8bbd0));
    g.drawRoundedRectangle(scope, 10.0f, 1.2f);

    // Subtle horizontal pitch grid lines
    g.setColour(juce::Colour(0x22f8bbd0));
    for (int i = 1; i < 6; ++i)
    {
        const float gy = scope.getY() + scope.getHeight() * (static_cast<float>(i) / 6.0f);
        g.drawHorizontalLine(static_cast<int>(gy), scope.getX() + 12.0f, scope.getRight() - 12.0f);
    }

    const float minMidi = 40.0f;
    const float maxMidi = 82.0f;
    auto mapY = [&](float midi)
    {
        const float norm = std::clamp((midi - minMidi) / (maxMidi - minMidi), 0.0f, 1.0f);
        return scope.getBottom() - 16.0f - norm * (scope.getHeight() - 32.0f);
    };

    juce::Path inPath;
    juce::Path outPath;
    bool inStarted = false;
    bool outStarted = false;

    for (size_t i = 0; i < kHistorySize; ++i)
    {
        const size_t idx = (historyHead + i) % kHistorySize;
        const float x = scope.getX() + 12.0f
                      + (static_cast<float>(i) / static_cast<float>(kHistorySize - 1)) * (scope.getWidth() - 24.0f);

        const float inM = inMidiHistory[idx];
        if (inM > 20.0f)
        {
            const float y = mapY(inM);
            if (!inStarted) { inPath.startNewSubPath(x, y); inStarted = true; }
            else { inPath.lineTo(x, y); }
        }
        else { inStarted = false; }

        const float outM = outMidiHistory[idx];
        if (outM > 20.0f)
        {
            const float y = mapY(outM);
            if (!outStarted) { outPath.startNewSubPath(x, y); outStarted = true; }
            else { outPath.lineTo(x, y); }
        }
        else { outStarted = false; }
    }

    g.setColour(juce::Colour(0x88b498aa));
    g.strokePath(inPath, juce::PathStrokeType(1.6f));

    g.setColour(juce::Colour(0xffff8fbe));
    g.strokePath(outPath, juce::PathStrokeType(2.6f, juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));

    // Readout inside scope top-right
    juce::String noteStr = "--";
    if (isVoiced && currentMidi >= 0)
    {
        const int octave = (currentMidi / 12) - 1;
        noteStr = juce::String(kNoteNames[currentMidi % 12]) + juce::String(octave);
    }

    g.setColour(juce::Colour(0xfffce8f0));
    g.setFont(juce::Font(juce::FontOptions(24.0f, juce::Font::bold)));
    g.drawText(noteStr, scope.reduced(16.0f, 10.0f), juce::Justification::topRight);

    juce::String centsStr = isVoiced
        ? ((currentCents >= 0.0f ? "+" : "") + juce::String(currentCents, 1) + " c")
        : "0.0 c";
    g.setColour(juce::Colour(0xfff4a4c0));
    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.drawText(centsStr, scope.reduced(16.0f, 38.0f), juce::Justification::topRight);
}

void AetherTuneAudioProcessorEditor::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    // Pastel rose anodized aluminum faceplate
    juce::ColourGradient bgGrad(juce::Colour(0xfffce8f0), 0.0f, 0.0f,
                                juce::Colour(0xffe7b7ca), 0.0f, bounds.getBottom(), false);
    g.setGradientFill(bgGrad);
    g.fillAll();

    g.setColour(juce::Colour(0x66844361));
    g.drawRect(bounds.reduced(1.0f), 1.5f);

    drawCyberSigils(g, bounds);

    // Brand Title
    g.setColour(juce::Colour(0xff23121e));
    g.setFont(juce::Font(juce::FontOptions(22.0f, juce::Font::bold)));
    g.drawText("AETHERTUNE", 0, 18, getWidth(), 28, juce::Justification::centred);

    g.setColour(juce::Colour(0xff6b3a54));
    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    g.drawText("VST3 VOCAL PITCH CORRECTOR", 0, 44, getWidth(), 16, juce::Justification::centred);

    // Live pitch display scope
    drawPitchScope(g, { 34.0f, 114.0f, static_cast<float>(getWidth() - 68), 152.0f });
}

void AetherTuneAudioProcessorEditor::resized()
{
    presetBox.setBounds(34, 74, 170, 28);
    rootBox.setBounds(216, 74, 84, 28);
    scaleBox.setBounds(312, 74, 148, 28);
    bypassButton.setBounds(getWidth() - 126, 74, 92, 28);

    const int knobSize = 132;
    const int yKnob = 290;
    const int center = getWidth() / 2;
    const int spacing = 210;

    speedSlider.setBounds(center - spacing - knobSize / 2, yKnob, knobSize, knobSize);
    speedLabel.setBounds(center - spacing - knobSize / 2, yKnob + knobSize + 2, knobSize, 22);

    humanizerSlider.setBounds(center - knobSize / 2, yKnob, knobSize, knobSize);
    humanizerLabel.setBounds(center - knobSize / 2, yKnob + knobSize + 2, knobSize, 22);

    vibratoSlider.setBounds(center + spacing - knobSize / 2, yKnob, knobSize, knobSize);
    vibratoLabel.setBounds(center + spacing - knobSize / 2, yKnob + knobSize + 2, knobSize, 22);
}
