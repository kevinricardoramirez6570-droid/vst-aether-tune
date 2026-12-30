#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace
{
    constexpr std::array<VocalPresetBounds, 6> kVocalPresets = {{
        { "Low Male",    82.0f,  294.0f },
        { "Tenor",      130.0f,  440.0f },
        { "Alto Tenor", 175.0f,  587.0f },
        { "Alto",       196.0f,  698.0f },
        { "Soprano",    262.0f, 1046.0f },
        { "Wide Vocal",  65.0f, 1318.0f }
    }};

    inline float hzToMidi(float hz) noexcept
    {
        return (hz > 0.0f) ? (69.0f + 12.0f * std::log2(hz / 440.0f)) : 0.0f;
    }

    inline float midiToHz(float midi) noexcept
    {
        return 440.0f * std::pow(2.0f, (midi - 69.0f) / 12.0f);
    }
}

AetherTuneAudioProcessor::AetherTuneAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
    speedParam     = apvts.getRawParameterValue("speed");
    humanizerParam = apvts.getRawParameterValue("humanizer");
    vibratoParam   = apvts.getRawParameterValue("vibrato");
    presetParam    = apvts.getRawParameterValue("preset");
    rootParam      = apvts.getRawParameterValue("root");
    scaleParam     = apvts.getRawParameterValue("scale");
    bypassParam    = apvts.getRawParameterValue("bypass");
}

juce::AudioProcessorValueTreeState::ParameterLayout AetherTuneAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ "speed", 1 }, "Speed",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 86.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ "humanizer", 1 }, "Humanizer",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 18.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ "vibrato", 1 }, "Vibrato",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 18.0f));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ "preset", 1 }, "Vocal Preset",
        juce::StringArray{ "Low Male", "Tenor", "Alto Tenor", "Alto", "Soprano", "Wide Vocal" }, 1));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ "root", 1 }, "Key",
        juce::StringArray{ "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ "scale", 1 }, "Scale",
        juce::StringArray{ "Chromatic", "Major", "Minor", "Pent. Minor", "Harm. Minor" }, 0));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ "bypass", 1 }, "Bypass", false));

    return { params.begin(), params.end() };
}

void AetherTuneAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused(samplesPerBlock);
    currentSampleRate = (sampleRate > 8000.0) ? sampleRate : 44100.0;
    pitchDetector.prepare(currentSampleRate);
    pitchShifter.prepare(currentSampleRate, getTotalNumOutputChannels());

    smoothedRatio = 1.0f;
    wetEnvelope = 0.0f;
    vibratoPhase = 0.0f;
    noteHoldSeconds = 0.0f;
    lastLockedMidi = -1;
    unvoicedHoldSamples = 0;
}

void AetherTuneAudioProcessor::releaseResources()
{
    pitchDetector.reset();
    pitchShifter.reset();
}

bool AetherTuneAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono()
        && mainOut != juce::AudioChannelSet::stereo())
        return false;

    if (mainIn != juce::AudioChannelSet::mono()
        && mainIn != juce::AudioChannelSet::stereo())
        return false;

    if (mainIn == juce::AudioChannelSet::stereo()
        && mainOut == juce::AudioChannelSet::mono())
        return false;

    return true;
}

float AetherTuneAudioProcessor::quantizeMidi(float midiFloat, int rootNote, int scaleIndex) const noexcept
{
    static constexpr int chromatic[12] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
    static constexpr int major[7]      = { 0, 2, 4, 5, 7, 9, 11 };
    static constexpr int minor[7]      = { 0, 2, 3, 5, 7, 8, 10 };
    static constexpr int pentMin[5]    = { 0, 3, 5, 7, 10 };
    static constexpr int harmMin[7]    = { 0, 2, 3, 5, 7, 8, 11 };

    const int* intervals = chromatic;
    int count = 12;

    switch (scaleIndex)
    {
        case 1: intervals = major;   count = 7; break;
        case 2: intervals = minor;   count = 7; break;
        case 3: intervals = pentMin; count = 5; break;
        case 4: intervals = harmMin; count = 7; break;
        default: break;
    }

    const int baseOct = static_cast<int>(std::floor(midiFloat / 12.0f));
    float bestMidi = std::round(midiFloat);
    float bestDist = 999.0f;

    for (int oct = baseOct - 1; oct <= baseOct + 1; ++oct)
    {
        for (int i = 0; i < count; ++i)
        {
            const float candidate = static_cast<float>(oct * 12 + ((rootNote + intervals[i]) % 12));
            const float dist = std::abs(candidate - midiFloat);
            if (dist < bestDist)
            {
                bestDist = dist;
                bestMidi = candidate;
            }
        }
    }

    return bestMidi;
}

void AetherTuneAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const int numChannels = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();
    const int numInputCh = getTotalNumInputChannels();

    for (int ch = numInputCh; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear(ch, 0, numSamples);

    const float speedNorm     = std::clamp(speedParam->load() / 100.0f, 0.0f, 1.0f);
    const float humanizerNorm = std::clamp(humanizerParam->load() / 100.0f, 0.0f, 1.0f);
    const float vibratoNorm   = std::clamp(vibratoParam->load() / 100.0f, 0.0f, 1.0f);
    const int presetIdx       = std::clamp(static_cast<int>(std::round(presetParam->load())),
                                           0, static_cast<int>(kVocalPresets.size()) - 1);
    const int rootIdx         = std::clamp(static_cast<int>(std::round(rootParam->load())), 0, 11);
    const int scaleIdx        = std::clamp(static_cast<int>(std::round(scaleParam->load())), 0, 4);
    const bool bypassed       = bypassParam->load() > 0.5f;

    const auto& preset = kVocalPresets[static_cast<size_t>(presetIdx)];
    const float invSr = 1.0f / static_cast<float>(currentSampleRate);
    constexpr float twoPi = 6.28318530718f;

    // Retune speed maps logarithmically from ~280 ms (0%) to ~1.5 ms hard-tune (100%)
    const float baseTau = 0.28f * std::pow(0.0053f, speedNorm);
    const int holdLimit = static_cast<int>(currentSampleRate * 0.045);

    for (int n = 0; n < numSamples; ++n)
    {
        float monoSum = 0.0f;
        const int activeInputs = std::max(1, std::min(numInputCh, numChannels));
        for (int ch = 0; ch < activeInputs; ++ch)
            monoSum += buffer.getReadPointer(ch)[n];
        const float monoIn = monoSum / static_cast<float>(activeInputs);

        if (pitchDetector.pushSample(monoIn, preset.minHz, preset.maxHz))
        {
            if (pitchDetector.isVoiced())
            {
                const float inHz = pitchDetector.getFrequencyHz();
                const float inMidi = hzToMidi(inHz);
                const float targetMidi = quantizeMidi(inMidi, rootIdx, scaleIdx);
                const int targetRounded = static_cast<int>(std::round(targetMidi));

                if (targetRounded != lastLockedMidi)
                {
                    lastLockedMidi = targetRounded;
                    noteHoldSeconds = 0.0f;
                }

                smoothedTargetMidi = targetMidi;
                unvoicedHoldSamples = 0;

                uiInputHz.store(inHz, std::memory_order_relaxed);
                uiTargetHz.store(midiToHz(targetMidi), std::memory_order_relaxed);
                uiTargetMidi.store(targetRounded, std::memory_order_relaxed);
                uiCentsOffset.store((inMidi - targetMidi) * 100.0f, std::memory_order_relaxed);
                uiVoiced.store(true, std::memory_order_relaxed);
            }
            else
            {
                if (unvoicedHoldSamples > holdLimit)
                {
                    noteHoldSeconds = 0.0f;
                    uiVoiced.store(false, std::memory_order_relaxed);
                    uiCentsOffset.store(0.0f, std::memory_order_relaxed);
                }
            }
        }

        const bool voiced = pitchDetector.isVoiced();
        if (!voiced)
            unvoicedHoldSamples = std::min(unvoicedHoldSamples + 1, holdLimit + 10);
        else
            noteHoldSeconds = std::min(noteHoldSeconds + invSr, 5.0f);

        float desiredRatio = 1.0f;
        if (voiced && !bypassed)
        {
            const float inHz = pitchDetector.getFrequencyHz();
            const float inMidi = hzToMidi(inHz);

            // Humanizer relaxes sustained pitch lock so natural emotion breathes
            const float sustainFactor = std::clamp((noteHoldSeconds - 0.05f) / 0.25f, 0.0f, 1.0f);
            const float driftAllow = humanizerNorm * sustainFactor * 0.45f;
            const float blendedTargetMidi = smoothedTargetMidi + (inMidi - smoothedTargetMidi) * driftAllow;

            // Vibrato adds gentle 5.4 Hz LFO after note attack (~220 ms ramp)
            vibratoPhase += 5.4f * invSr;
            if (vibratoPhase >= 1.0f)
                vibratoPhase -= 1.0f;
            const float vibRamp = std::clamp(noteHoldSeconds / 0.22f, 0.0f, 1.0f);
            const float vibSemitones = std::sin(twoPi * vibratoPhase) * (vibratoNorm * 0.28f * vibRamp);

            const float finalTargetMidi = blendedTargetMidi + vibSemitones;
            const float targetHz = midiToHz(finalTargetMidi);
            desiredRatio = std::clamp(targetHz / std::max(40.0f, inHz), 0.5f, 2.0f);
        }

        // Smooth glide coefficient adjusted by Humanizer on held notes
        const float sustainRelax = 1.0f + humanizerNorm * std::clamp((noteHoldSeconds - 0.06f) / 0.2f, 0.0f, 1.0f) * 8.0f;
        const float effectiveTau = baseTau * sustainRelax;
        const float alpha = 1.0f - std::exp(-invSr / std::max(0.0008f, effectiveTau));
        smoothedRatio += (desiredRatio - smoothedRatio) * alpha;

        // Smooth crossfade to clean latency-matched consonants during silence/sibilants
        const float wetTarget = (!bypassed && voiced) ? 1.0f : 0.0f;
        const float wetCoeff = (wetTarget > wetEnvelope) ? 0.0045f : 0.0018f;
        wetEnvelope += (wetTarget - wetEnvelope) * wetCoeff;

        pitchShifter.advancePhase(smoothedRatio);

        if (voiced)
            uiOutputHz.store(pitchDetector.getFrequencyHz() * smoothedRatio, std::memory_order_relaxed);
        else
            uiOutputHz.store(0.0f, std::memory_order_relaxed);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float inSample = (ch < numInputCh)
                ? buffer.getReadPointer(ch)[n]
                : buffer.getReadPointer(0)[n];
            buffer.getWritePointer(ch)[n] = pitchShifter.processChannel(ch, inSample, wetEnvelope);
        }
    }
}

juce::AudioProcessorEditor* AetherTuneAudioProcessor::createEditor()
{
    return new AetherTuneAudioProcessorEditor(*this);
}

void AetherTuneAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void AetherTuneAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AetherTuneAudioProcessor();
}
