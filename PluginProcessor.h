#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "PresetManager.h"
#include <array>
#include <atomic>

class MapleAudioProcessor : public juce::AudioProcessor
{
public:
    MapleAudioProcessor();
    ~MapleAudioProcessor() override = default;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState apvts;
    PresetManager presetManager { apvts };

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Lock-free telemetry for UI meters
    std::atomic<float> meterInDb  { -100.0f };
    std::atomic<float> meterOutDb { -100.0f };

    // Lock-free pre- and post-EQ spectrum FIFOs for UI analyzer
    static constexpr int fftFifoCapacity = 8192;
    juce::AbstractFifo preFftFifo  { fftFifoCapacity };
    juce::AbstractFifo postFftFifo { fftFifoCapacity };
    std::array<float, fftFifoCapacity> preFftRing  {};
    std::array<float, fftFifoCapacity> postFftRing {};
    std::atomic<double> activeSampleRate { 48000.0 };

    void pushFftSamples (juce::AbstractFifo& fifo,
                         std::array<float, fftFifoCapacity>& ring,
                         const float* left,
                         const float* right,
                         int numChannels,
                         int numSamples) noexcept
    {
        if (numSamples <= 0 || left == nullptr)
            return;

        int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
        fifo.prepareToWrite (numSamples, start1, size1, start2, size2);

        auto writeSpan = [&] (int dstStart, int srcOffset, int count)
        {
            for (int i = 0; i < count; ++i)
            {
                const float l = left[srcOffset + i];
                const float r = (numChannels > 1 && right != nullptr) ? right[srcOffset + i] : l;
                ring[static_cast<size_t> (dstStart + i)] = 0.5f * (l + r);
            }
        };

        if (size1 > 0) writeSpan (start1, 0, size1);
        if (size2 > 0) writeSpan (start2, size1, size2);
        fifo.finishedWrite (size1 + size2);
    }

    void pushPreFftSamples (const float* left, const float* right, int numChannels, int numSamples) noexcept
    {
        pushFftSamples (preFftFifo, preFftRing, left, right, numChannels, numSamples);
    }

    void pushPostFftSamples (const float* left, const float* right, int numChannels, int numSamples) noexcept
    {
        pushFftSamples (postFftFifo, postFftRing, left, right, numChannels, numSamples);
    }

    // Shared Baxandall magnitude calculation for accurate UI EQ plotting
    static float computeBaxandallMagnitudeDb (float freqHz,
                                              float lowFreq, float lowGainDb,
                                              float highFreq, float highGainDb);

private:
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 3> oversamplers;
    int currentOsIndex = 1; // Default 4x
    double baseSampleRate = 48000.0;
    int maxBlockSize = 512;

    // 2-Band Stereo Baxandall EQ Filters
    juce::dsp::IIR::Filter<float> lowShelfL, lowShelfR;
    juce::dsp::IIR::Filter<float> highShelfL, highShelfR;
    float lastLowFreq  = -1.0f, lastLowGain  = -999.0f;
    float lastHighFreq = -1.0f, lastHighGain = -999.0f;
    double lastFilterRate = -1.0;

    struct StageState
    {
        float tapePreL = 0.0f, tapePreR = 0.0f;
        float tapeDeL  = 0.0f, tapeDeR  = 0.0f;
        float xfmrMemL = 0.0f, xfmrMemR = 0.0f;
        float fetEnvL  = 0.0f, fetEnvR  = 0.0f;
        float dcBlockInL = 0.0f, dcBlockOutL = 0.0f;
        float dcBlockInR = 0.0f, dcBlockOutR = 0.0f;

        void reset()
        {
            tapePreL = tapePreR = 0.0f;
            tapeDeL  = tapeDeR  = 0.0f;
            xfmrMemL = xfmrMemR = 0.0f;
            fetEnvL  = fetEnvR  = 0.0f;
            dcBlockInL = dcBlockOutL = 0.0f;
            dcBlockInR = dcBlockOutR = 0.0f;
        }
    };
    std::array<StageState, 3> stageStates;
    std::array<bool, 3> prevStageEnabled { true, true, true };

    // Parameter smoothers
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> inGainSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outGainSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> mixSmoothed;
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 3> driveSmoothed;
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, 3> stageMixSmoothed;

    void updateBaxandallFilters (double osRate, float lowFreq, float lowGainDb, float highFreq, float highGainDb);
    static float processTopologySample (float x, int type, float driveScaled, bool is2xMode,
                                        double osRate, StageState& st, bool isLeft);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MapleAudioProcessor)
};