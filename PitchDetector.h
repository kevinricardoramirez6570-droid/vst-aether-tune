#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <vector>

class VocalPitchDetector
{
public:
    void prepare(double newSampleRate)
    {
        sampleRate = (newSampleRate > 8000.0) ? newSampleRate : 44100.0;

        // 1-pole high-pass at ~65 Hz removes rumble and plosives before pitch tracking
        constexpr float hpfCutoffHz = 65.0f;
        const float rc = 1.0f / (2.0f * 3.14159265f * hpfCutoffHz);
        const float dt = 1.0f / static_cast<float>(sampleRate);
        hpfCoeff = rc / (rc + dt);
        hpfPrevIn = 0.0f;
        hpfPrevOut = 0.0f;

        // Analysis window scales smoothly for 44.1 / 48 / 96 kHz
        windowSize = std::clamp(static_cast<int>(sampleRate * 0.028), 1024, 4096);
        halfWindow = windowSize / 2;
        hopSize = std::max(128, windowSize / 8);

        // Ring buffer stores enough samples for lowest vocal fundamental (~65 Hz)
        const int ringSize = windowSize * 2;
        ringBuffer.assign(static_cast<size_t>(ringSize), 0.0f);
        analysisFrame.assign(static_cast<size_t>(windowSize), 0.0f);
        yinBuffer.assign(static_cast<size_t>(halfWindow + 1), 0.0f);

        writePos = 0;
        samplesSinceAnalysis = 0;
        lastValidHz = 0.0f;
        lastRms = 0.0f;
        hasPitch = false;
        medianHistory.fill(0.0f);
        medianIndex = 0;
    }

    void reset()
    {
        std::fill(ringBuffer.begin(), ringBuffer.end(), 0.0f);
        writePos = 0;
        samplesSinceAnalysis = 0;
        hpfPrevIn = 0.0f;
        hpfPrevOut = 0.0f;
        lastValidHz = 0.0f;
        lastRms = 0.0f;
        hasPitch = false;
        medianHistory.fill(0.0f);
        medianIndex = 0;
    }

    // Returns true whenever a fresh pitch analysis frame completed
    bool pushSample(float inputMono, float minHz, float maxHz)
    {
        const float filtered = hpfCoeff * (hpfPrevOut + inputMono - hpfPrevIn);
        hpfPrevIn = inputMono;
        hpfPrevOut = filtered;

        const int ringSize = static_cast<int>(ringBuffer.size());
        ringBuffer[static_cast<size_t>(writePos)] = filtered;
        writePos = (writePos + 1) % ringSize;
        ++samplesSinceAnalysis;

        if (samplesSinceAnalysis < hopSize)
            return false;

        samplesSinceAnalysis = 0;
        analyseLatestFrame(minHz, maxHz);
        return true;
    }

    float getFrequencyHz() const noexcept { return lastValidHz; }
    float getRmsLevel() const noexcept { return lastRms; }
    bool isVoiced() const noexcept { return hasPitch; }

private:
    void analyseLatestFrame(float minHz, float maxHz)
    {
        const int ringSize = static_cast<int>(ringBuffer.size());
        float energy = 0.0f;

        int readPos = writePos - windowSize;
        if (readPos < 0)
            readPos += ringSize;

        for (int i = 0; i < windowSize; ++i)
        {
            const float s = ringBuffer[static_cast<size_t>(readPos)];
            analysisFrame[static_cast<size_t>(i)] = s;
            energy += s * s;
            readPos = (readPos + 1) % ringSize;
        }

        lastRms = std::sqrt(energy / static_cast<float>(windowSize));

        // Noise gate (~ -42 dBFS) prevents breath/room hum from triggering false notes
        if (lastRms < 0.008f)
        {
            hasPitch = false;
            return;
        }

        const float safeMinHz = std::max(50.0f, minHz);
        const float safeMaxHz = std::max(safeMinHz + 40.0f, maxHz);

        const int minLag = std::max(2, static_cast<int>(sampleRate / safeMaxHz));
        const int maxLag = std::min(halfWindow - 1, static_cast<int>(sampleRate / safeMinHz));

        if (maxLag <= minLag + 2)
        {
            hasPitch = false;
            return;
        }

        // Step 1: YIN squared difference function
        yinBuffer[0] = 1.0f;
        float runningSum = 0.0f;

        for (int tau = 1; tau <= maxLag + 1; ++tau)
        {
            float sum = 0.0f;
            for (int i = 0; i < halfWindow; ++i)
            {
                const float diff = analysisFrame[static_cast<size_t>(i)]
                                 - analysisFrame[static_cast<size_t>(i + tau)];
                sum += diff * diff;
            }
            // Step 2: Cumulative mean normalized difference (CMND)
            runningSum += sum;
            yinBuffer[static_cast<size_t>(tau)] = (runningSum > 1.0e-12f)
                ? (sum * static_cast<float>(tau) / runningSum)
                : 1.0f;
        }

        // Step 3: Absolute threshold with local minimum search
        constexpr float threshold = 0.14f;
        int bestTau = -1;

        for (int tau = minLag; tau <= maxLag; ++tau)
        {
            if (yinBuffer[static_cast<size_t>(tau)] < threshold)
            {
                while (tau + 1 <= maxLag
                       && yinBuffer[static_cast<size_t>(tau + 1)] < yinBuffer[static_cast<size_t>(tau)])
                {
                    ++tau;
                }
                bestTau = tau;
                break;
            }
        }

        // Fallback: global minimum if confidence is still solid (< 0.34)
        if (bestTau < 0)
        {
            float minVal = 1.0f;
            int minTau = -1;
            for (int tau = minLag; tau <= maxLag; ++tau)
            {
                const float v = yinBuffer[static_cast<size_t>(tau)];
                if (v < minVal)
                {
                    minVal = v;
                    minTau = tau;
                }
            }
            if (minVal < 0.34f)
                bestTau = minTau;
        }

        if (bestTau <= 0)
        {
            hasPitch = false;
            return;
        }

        // Step 4: Parabolic interpolation for sub-sample frequency precision
        float refinedTau = static_cast<float>(bestTau);
        if (bestTau > minLag && bestTau < maxLag)
        {
            const float s0 = yinBuffer[static_cast<size_t>(bestTau - 1)];
            const float s1 = yinBuffer[static_cast<size_t>(bestTau)];
            const float s2 = yinBuffer[static_cast<size_t>(bestTau + 1)];
            const float denom = 2.0f * (s0 - 2.0f * s1 + s2);
            if (std::abs(denom) > 1.0e-7f)
            {
                const float delta = std::clamp((s0 - s2) / denom, -0.5f, 0.5f);
                refinedTau += delta;
            }
        }

        const float rawHz = static_cast<float>(sampleRate) / refinedTau;
        if (rawHz < safeMinHz || rawHz > safeMaxHz || !std::isfinite(rawHz))
        {
            hasPitch = false;
            return;
        }

        // Step 5: 3-frame median filter suppresses single-frame octave glitches
        medianHistory[static_cast<size_t>(medianIndex)] = rawHz;
        medianIndex = (medianIndex + 1) % 3;

        float sorted[3] = { medianHistory[0], medianHistory[1], medianHistory[2] };
        if (sorted[0] > 0.0f && sorted[1] > 0.0f && sorted[2] > 0.0f)
        {
            std::sort(std::begin(sorted), std::end(sorted));
            lastValidHz = sorted[1];
        }
        else
        {
            lastValidHz = rawHz;
        }

        hasPitch = true;
    }

    double sampleRate = 44100.0;
    int windowSize = 1200;
    int halfWindow = 600;
    int hopSize = 150;

    std::vector<float> ringBuffer;
    std::vector<float> analysisFrame;
    std::vector<float> yinBuffer;

    int writePos = 0;
    int samplesSinceAnalysis = 0;

    float hpfCoeff = 0.99f;
    float hpfPrevIn = 0.0f;
    float hpfPrevOut = 0.0f;

    float lastValidHz = 0.0f;
    float lastRms = 0.0f;
    bool hasPitch = false;

    std::array<float, 3> medianHistory{};
    int medianIndex = 0;
};
