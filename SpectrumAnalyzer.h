#pragma once

#ifndef HWY_COMPILE_ONLY_STATIC
 #define HWY_COMPILE_ONLY_STATIC
#endif

#include <hwy/highway.h>
#include <zldsp_fft_rfft-inl.hpp>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cmath>
#include <algorithm>

class MapleSpectrumAnalyzer
{
public:
    static constexpr size_t fftOrder = 12;               // 2^12 = 4096 samples
    static constexpr size_t fftSize  = 1u << fftOrder;   // 4096
    static constexpr size_t numBins  = fftSize / 2 + 1;  // 2049

    MapleSpectrumAnalyzer()
    {
        // Precompute periodic Hann window and coherent gain compensation
        constexpr float twoPi = 6.28318530717958647692f;
        for (size_t i = 0; i < fftSize; ++i)
        {
            window[i] = 0.5f * (1.0f - std::cos (twoPi * static_cast<float> (i)
                                                 / static_cast<float> (fftSize)));
        }

        // Hann window coherent gain = 0.5; single-sided scale = 2.0 / (fftSize * 0.5) = 4.0 / fftSize
        // Squared magnitude scale = (4.0 / fftSize)^2
        const float ampScale = 4.0f / static_cast<float> (fftSize);
        sqrMagScale = ampScale * ampScale;

        smoothedDb.fill (-100.0f);
    }

    void reset()
    {
        ringBuffer.fill (0.0f);
        writePos = 0;
        samplesSinceLastFft = 0;
        smoothedDb.fill (-100.0f);
        hasValidFrame = false;
    }

    void pushSamples (const float* samples, int numSamples)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            ringBuffer[writePos] = samples[i];
            writePos = (writePos + 1) & (fftSize - 1);
        }
        samplesSinceLastFft += static_cast<size_t> (numSamples);
    }

    // Call from UI timerCallback(); runs FFT when enough new samples arrive
    bool processIfReady()
    {
        // Update at ~512-sample hop (8x overlap at 4096) whenever new audio arrives
        if (samplesSinceLastFft < 512)
            return false;

        samplesSinceLastFft = 0;

        // Unwrap circular ring buffer into contiguous windowed FFT input
        for (size_t i = 0; i < fftSize; ++i)
        {
            const size_t idx = (writePos + i) & (fftSize - 1);
            fftInput[i] = ringBuffer[idx] * window[i];
        }

        rfft.forward_sqr_mag (fftInput.data(), sqrMagOutput.data());

        // Convert squared magnitudes to dBFS with fast-attack / smooth-release ballistics
        constexpr float minDb = -90.0f;
        constexpr float maxDb =   6.0f;
        constexpr float attackCoeff  = 0.65f;
        constexpr float releaseCoeff = 0.16f;

        for (size_t bin = 1; bin < numBins; ++bin)
        {
            // Apply +3 dB/oct tilt compensation (pink-noise perceptual balance)
            const float tiltDb = 3.0f * std::log2 (static_cast<float> (bin));

            float scaledSqr = sqrMagOutput[bin] * sqrMagScale;
            if (bin == numBins - 1)
                scaledSqr *= 0.25f; // Nyquist bin is not doubled

            const float rawDb = (scaledSqr > 1.0e-12f)
                                    ? (10.0f * std::log10 (scaledSqr) + tiltDb)
                                    : minDb;

            const float targetDb = juce::jlimit (minDb, maxDb, rawDb);
            const float prevDb   = smoothedDb[bin];
            const float coeff    = (targetDb > prevDb) ? attackCoeff : releaseCoeff;
            smoothedDb[bin]      = prevDb + coeff * (targetDb - prevDb);
        }

        hasValidFrame = true;
        return true;
    }

    juce::Path buildSpectrumPath (juce::Rectangle<float> bounds,
                                  double sampleRate,
                                  float minFreq = 20.0f,
                                  float maxFreq = 20000.0f,
                                  float minDb   = -72.0f,
                                  float maxDb   =   6.0f) const
    {
        juce::Path path;
        if (! hasValidFrame || sampleRate <= 0.0 || bounds.getWidth() <= 2.0f)
            return path;

        const float width  = bounds.getWidth();
        const float height = bounds.getHeight();
        const float left   = bounds.getX();
        const float bottom = bounds.getBottom();
        const float logRange = std::log10 (maxFreq / minFreq);
        const float nyquist  = static_cast<float> (sampleRate * 0.5);

        path.startNewSubPath (left, bottom);

        // Step every 2 pixels across the EQ viewport for smooth, low-CPU Bezier/polyline contour
        const int numSteps = juce::jmax (64, static_cast<int> (width * 0.5f));
        for (int step = 0; step <= numSteps; ++step)
        {
            const float normX = static_cast<float> (step) / static_cast<float> (numSteps);
            const float freq  = minFreq * std::pow (10.0f, normX * logRange);

            if (freq >= nyquist)
            {
                path.lineTo (left + normX * width, bottom);
                continue;
            }

            const float exactBin = (freq / static_cast<float> (sampleRate)) * static_cast<float> (fftSize);
            const size_t bin0 = juce::jlimit<size_t> (1, numBins - 2, static_cast<size_t> (exactBin));
            const size_t bin1 = bin0 + 1;
            const float frac  = exactBin - static_cast<float> (bin0);

            const float interpDb = smoothedDb[bin0] + frac * (smoothedDb[bin1] - smoothedDb[bin0]);
            const float normY    = juce::jlimit (0.0f, 1.0f, (interpDb - minDb) / (maxDb - minDb));
            const float x        = left + normX * width;
            const float y        = bottom - normY * height;

            path.lineTo (x, y);
        }

        path.lineTo (bounds.getRight(), bottom);
        path.closeSubPath();
        return path;
    }

private:
    zldsp::fft::HWY_NAMESPACE::RFFT<float> rfft { fftOrder };

    alignas (32) std::array<float, fftSize> window {};
    alignas (32) std::array<float, fftSize> fftInput {};
    alignas (32) std::array<float, numBins> sqrMagOutput {};

    std::array<float, fftSize> ringBuffer {};
    std::array<float, numBins> smoothedDb {};

    size_t writePos = 0;
    size_t samplesSinceLastFft = 0;
    float sqrMagScale = 1.0f;
    bool hasValidFrame = false;
};