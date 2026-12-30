#pragma once

#include <JuceHeader.h>
#include <array>
#include "PluginProcessor.h"
#include "CyberSigilLookAndFeel.h"

class AetherTuneAudioProcessorEditor : public juce::AudioProcessorEditor,
                                       private juce::Timer
{
public:
    explicit AetherTuneAudioProcessorEditor(AetherTuneAudioProcessor&);
    ~AetherTuneAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void drawCyberSigils(juce::Graphics&, juce::Rectangle<float> bounds) const;
    void drawPitchScope(juce::Graphics&, juce::Rectangle<float> scopeBounds) const;

    AetherTuneAudioProcessor& audioProcessor;
    CyberSigilLookAndFeel sigilLookAndFeel;

    juce::Slider speedSlider;
    juce::Slider humanizerSlider;
    juce::Slider vibratoSlider;

    juce::Label speedLabel;
    juce::Label humanizerLabel;
    juce::Label vibratoLabel;

    juce::ComboBox presetBox;
    juce::ComboBox rootBox;
    juce::ComboBox scaleBox;
    juce::ToggleButton bypassButton{ "BYPASS" };

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<SliderAttachment> speedAttach;
    std::unique_ptr<SliderAttachment> humanizerAttach;
    std::unique_ptr<SliderAttachment> vibratoAttach;
    std::unique_ptr<ComboAttachment>  presetAttach;
    std::unique_ptr<ComboAttachment>  rootAttach;
    std::unique_ptr<ComboAttachment>  scaleAttach;
    std::unique_ptr<ButtonAttachment> bypassAttach;

    static constexpr size_t kHistorySize = 96;
    std::array<float, kHistorySize> inMidiHistory{};
    std::array<float, kHistorySize> outMidiHistory{};
    size_t historyHead = 0;

    float currentCents = 0.0f;
    int currentMidi = -1;
    bool isVoiced = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AetherTuneAudioProcessorEditor)
};
