#pragma once

#include <JuceHeader.h>
#include <atomic>
#include "PitchDetector.h"
#include "PitchShifter.h"

struct VocalPresetBounds
{
    const char* name;
    float minHz;
    float maxHz;
};

class AetherTuneAudioProcessor : public juce::AudioProcessor
{
public:
    AetherTuneAudioProcessor();
    ~AetherTuneAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "AetherTune"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Lock-free telemetry consumed by the GUI timer
    std::atomic<float> uiInputHz{ 0.0f };
    std::atomic<float> uiTargetHz{ 0.0f };
    std::atomic<float> uiOutputHz{ 0.0f };
    std::atomic<float> uiCentsOffset{ 0.0f };
    std::atomic<int>   uiTargetMidi{ -1 };
    std::atomic<bool>  uiVoiced{ false };

private:
    float quantizeMidi(float midiFloat, int rootNote, int scaleIndex) const noexcept;

    VocalPitchDetector pitchDetector;
    VocalPitchShifter pitchShifter;

    std::atomic<float>* speedParam = nullptr;
    std::atomic<float>* humanizerParam = nullptr;
    std::atomic<float>* vibratoParam = nullptr;
    std::atomic<float>* presetParam = nullptr;
    std::atomic<float>* rootParam = nullptr;
    std::atomic<float>* scaleParam = nullptr;
    std::atomic<float>* bypassParam = nullptr;

    double currentSampleRate = 44100.0;
    float smoothedTargetMidi = 60.0f;
    float smoothedRatio = 1.0f;
    float wetEnvelope = 0.0f;
    float vibratoPhase = 0.0f;
    float noteHoldSeconds = 0.0f;
    int lastLockedMidi = -1;
    int unvoicedHoldSamples = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AetherTuneAudioProcessor)
};
