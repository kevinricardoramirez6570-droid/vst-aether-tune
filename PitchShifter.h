#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

class VocalPitchShifter
{
public:
    void prepare(double newSampleRate, int maxChannels)
    {
        sampleRate = (newSampleRate > 8000.0) ? newSampleRate : 44100.0;
        const int chCount = std::max(1, maxChannels);

        // 32 ms grain window balances low vocal latency with warm fundamental stability
        windowLength = std::clamp(static_cast<float>(sampleRate * 0.032), 512.0f, 4096.0f);
        minDelay = 4.0f;
        meanDelay = minDelay + 0.5f * windowLength;

        int requiredSize = static_cast<int>(windowLength * 3.0f) + 64;
        bufferSize = 1;
        while (bufferSize < requiredSize)
            bufferSize <<= 1;
        bufferMask = bufferSize - 1;

        delayLines.assign(static_cast<size_t>(chCount), std::vector<float>(static_cast<size_t>(bufferSize), 0.0f));
        writePos = 0;
        phase = 0.0f;
    }

    void reset()
    {
        for (auto& ch : delayLines)
            std::fill(ch.begin(), ch.end(), 0.0f);
        writePos = 0;
        phase = 0.0f;
    }

    void advancePhase(float ratio) noexcept
    {
        const float clampedRatio = std::clamp(ratio, 0.5f, 2.0f);
        const float rate = (1.0f - clampedRatio) / windowLength;
        phase += rate;
        while (phase >= 1.0f)
            phase -= 1.0f;
        while (phase < 0.0f)
            phase += 1.0f;
        writePos = (writePos + 1) & bufferMask;
    }

    float processChannel(int channel, float inputSample, float wetAmount) noexcept
    {
        if (channel < 0 || channel >= static_cast<int>(delayLines.size()))
            return inputSample;

        auto& buf = delayLines[static_cast<size_t>(channel)];
        buf[static_cast<size_t>(writePos)] = inputSample;

        const float phaseA = phase;
        float phaseB = phase + 0.5f;
        if (phaseB >= 1.0f)
            phaseB -= 1.0f;

        const float delayA = minDelay + phaseA * windowLength;
        const float delayB = minDelay + phaseB * windowLength;

        constexpr float twoPi = 6.28318530718f;
        const float winA = 0.5f - 0.5f * std::cos(twoPi * phaseA);
        const float winB = 1.0f - winA; // Exact constant-power complementary Hann

        const float shifted = readHermite(buf, delayA) * winA
                            + readHermite(buf, delayB) * winB;

        // Latency-matched dry tap keeps unvoiced consonants sharp with zero smearing
        const float alignedDry = readHermite(buf, meanDelay);

        const float out = alignedDry + (shifted - alignedDry) * std::clamp(wetAmount, 0.0f, 1.0f);
        return std::clamp(out, -1.5f, 1.5f);
    }

private:
    float readHermite(const std::vector<float>& buf, float delaySamples) const noexcept
    {
        const float readPos = static_cast<float>(writePos) - delaySamples;
        const int idx = static_cast<int>(std::floor(readPos));
        const float frac = readPos - static_cast<float>(idx);

        const float y0 = buf[static_cast<size_t>((idx - 1) & bufferMask)];
        const float y1 = buf[static_cast<size_t>((idx)     & bufferMask)];
        const float y2 = buf[static_cast<size_t>((idx + 1) & bufferMask)];
        const float y3 = buf[static_cast<size_t>((idx + 2) & bufferMask)];

        // 4-point Catmull-Rom / Hermite interpolation for clean vocal transients
        const float c0 = y1;
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);

        return ((c3 * frac + c2) * frac + c1) * frac + c0;
    }

    double sampleRate = 44100.0;
    float windowLength = 1411.0f;
    float minDelay = 4.0f;
    float meanDelay = 709.5f;
    int bufferSize = 4096;
    int bufferMask = 4095;
    int writePos = 0;
    float phase = 0.0f;
    std::vector<std::vector<float>> delayLines;
};
