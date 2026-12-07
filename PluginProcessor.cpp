#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <algorithm>
#include <complex>

MapleAudioProcessor::MapleAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout MapleAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    const juce::StringArray topologies {
        "Tube", "73 Class-A", "Vintage Tape", "FET",
        "Dirty FET", "Transformer", "Thick Tube", "MOSFET Boost"
    };
    const juce::StringArray eqPositions { "Pre-Stage 1", "Post-Stage 1", "Post-Stage 2", "Post-Stage 3" };
    const juce::StringArray osChoices { "2x", "4x", "8x" };

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "inTrim", 1 }, "Input Trim",
        juce::NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    // Stage 1: 73 Class-A (index 1) @ 25%, Enabled
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "stage1On", 1 }, "Stage 1 Active", true));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "stage1Type", 1 }, "Stage 1 Type", topologies, 1));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "stage1Drive", 1 }, "Stage 1 Drive",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    // Stage 2: Vintage Tape (index 2) @ 25%, Enabled
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "stage2On", 1 }, "Stage 2 Active", true));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "stage2Type", 1 }, "Stage 2 Type", topologies, 2));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "stage2Drive", 1 }, "Stage 2 Drive",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    // Stage 3: Tube (index 0) @ 25%, Enabled
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "stage3On", 1 }, "Stage 3 Active", true));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "stage3Type", 1 }, "Stage 3 Type", topologies, 0));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "stage3Drive", 1 }, "Stage 3 Drive",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    // 2x Drive Range Toggle: Off
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "drive2x", 1 }, "2x Drive Range", false));

    // EQ Routing: Pre-Stage 1 (index 0), Flat @ 80 Hz and 8 kHz
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "eqPos", 1 }, "EQ Position", eqPositions, 0));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "lowFreq", 1 }, "Low Shelf Freq",
        juce::NormalisableRange<float> (20.0f, 400.0f, 1.0f, 0.5f), 80.0f,
        juce::AudioParameterFloatAttributes().withLabel ("Hz")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "lowGain", 1 }, "Low Shelf Gain",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.05f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "highFreq", 1 }, "High Shelf Freq",
        juce::NormalisableRange<float> (2000.0f, 20000.0f, 10.0f, 0.5f), 8000.0f,
        juce::AudioParameterFloatAttributes().withLabel ("Hz")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "highGain", 1 }, "High Shelf Gain",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.05f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    // Oversampling: 4x (index 1)
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "oversampling", 1 }, "Oversampling", osChoices, 1));

    // Output Trim: 0.0 dB default (internal +12 dB compensation sits under the hood)
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "outTrim", 1 }, "Output Trim",
        juce::NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    // Mix: 100% default
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mix", 1 }, "Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    return { params.begin(), params.end() };
}

void MapleAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    baseSampleRate = sampleRate;
    maxBlockSize   = samplesPerBlock;
    activeSampleRate.store (sampleRate, std::memory_order_relaxed);
    preFftFifo.reset();
    postFftFifo.reset();

    for (int i = 0; i < 3; ++i)
    {
        oversamplers[static_cast<size_t> (i)] = std::make_unique<juce::dsp::Oversampling<float>> (
            2, i + 1, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true);
        oversamplers[static_cast<size_t> (i)]->initProcessing (static_cast<size_t> (samplesPerBlock));
    }

    currentOsIndex = juce::jlimit (0, 2, static_cast<int> (apvts.getRawParameterValue ("oversampling")->load()));
    const int factor = 1 << (currentOsIndex + 1);
    const double osRate = baseSampleRate * static_cast<double> (factor);

    juce::dsp::ProcessSpec osSpec;
    osSpec.sampleRate       = osRate;
    osSpec.maximumBlockSize = static_cast<juce::uint32> (samplesPerBlock * factor);
    osSpec.numChannels      = 2;

    lowShelfL.prepare (osSpec);
    lowShelfR.prepare (osSpec);
    highShelfL.prepare (osSpec);
    highShelfR.prepare (osSpec);
    lowShelfL.reset();
    lowShelfR.reset();
    highShelfL.reset();
    highShelfR.reset();

    lastLowFreq = lastHighFreq = -1.0f;
    lastLowGain = lastHighGain = -999.0f;
    lastFilterRate = -1.0;

    for (auto& st : stageStates)
        st.reset();

    const double rampSec = 0.015;
    inGainSmoothed.reset (osRate, rampSec);
    outGainSmoothed.reset (osRate, rampSec);
    mixSmoothed.reset (osRate, rampSec);
    for (auto& d : driveSmoothed)
        d.reset (osRate, rampSec);

    setLatencySamples (static_cast<int> (std::round (oversamplers[static_cast<size_t> (currentOsIndex)]->getLatencyInSamples())));
}

void MapleAudioProcessor::releaseResources()
{
    for (auto& os : oversamplers)
        if (os)
            os->reset();
}

bool MapleAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainOutputChannelSet() == layouts.getMainInputChannelSet();
}

void MapleAudioProcessor::updateBaxandallFilters (double osRate, float lowFreq, float lowGainDb, float highFreq, float highGainDb)
{
    constexpr float baxQ = 0.55f;
    const float maxNyquist = static_cast<float> (osRate) * 0.45f;
    lowFreq  = juce::jmin (lowFreq,  maxNyquist);
    highFreq = juce::jmin (highFreq, maxNyquist);

    if (std::abs (osRate - lastFilterRate) > 1.0
        || std::abs (lowFreq - lastLowFreq) > 0.1f
        || std::abs (lowGainDb - lastLowGain) > 0.01f)
    {
        lastLowFreq = lowFreq;
        lastLowGain = lowGainDb;
        auto lowCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf (
            osRate, lowFreq, baxQ, juce::Decibels::decibelsToGain (lowGainDb));
        *lowShelfL.coefficients = *lowCoeffs;
        *lowShelfR.coefficients = *lowCoeffs;
    }

    if (std::abs (osRate - lastFilterRate) > 1.0
        || std::abs (highFreq - lastHighFreq) > 1.0f
        || std::abs (highGainDb - lastHighGain) > 0.01f)
    {
        lastHighFreq = highFreq;
        lastHighGain = highGainDb;
        auto highCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf (
            osRate, highFreq, baxQ, juce::Decibels::decibelsToGain (highGainDb));
        *highShelfL.coefficients = *highCoeffs;
        *highShelfR.coefficients = *highCoeffs;
    }

    lastFilterRate = osRate;
}

float MapleAudioProcessor::computeBaxandallMagnitudeDb (float freqHz,
                                                        float lowFreq, float lowGainDb,
                                                        float highFreq, float highGainDb)
{
    constexpr float baxQ = 0.55f;
    const double fs = 192000.0;

    auto evalBiquadDb = [&] (juce::dsp::IIR::Coefficients<float>::Ptr coeffs) -> float
    {
        const double w = 2.0 * juce::MathConstants<double>::pi * static_cast<double> (freqHz) / fs;
        const std::complex<double> z1 = std::polar (1.0, -w);
        const std::complex<double> z2 = std::polar (1.0, -2.0 * w);

        const auto* c = coeffs->getRawCoefficients();
        const std::complex<double> num = static_cast<double> (c[0]) + static_cast<double> (c[1]) * z1 + static_cast<double> (c[2]) * z2;
        const std::complex<double> den = 1.0 + static_cast<double> (c[3]) * z1 + static_cast<double> (c[4]) * z2;
        const double mag = std::abs (num / den);
        return static_cast<float> (20.0 * std::log10 (std::max (1.0e-6, mag)));
    };

    auto lowC  = juce::dsp::IIR::Coefficients<float>::makeLowShelf  (fs, lowFreq,  baxQ, juce::Decibels::decibelsToGain (lowGainDb));
    auto highC = juce::dsp::IIR::Coefficients<float>::makeHighShelf (fs, highFreq, baxQ, juce::Decibels::decibelsToGain (highGainDb));

    return evalBiquadDb (lowC) + evalBiquadDb (highC);
}

float MapleAudioProcessor::processTopologySample (float x, int type, float driveScaled, bool is2xMode,
                                                  double osRate, StageState& st, bool isLeft)
{
    if (driveScaled <= 0.0001f)
        return x;

    // 1x = 0.25x scale (up to ~2.1x internal drive); 2x = 0.85x scale (up to ~5.1x internal drive + extra bias push)
    const float preGain = 1.0f + driveScaled * 4.8f;
    const float driven  = x * preGain;
    float shaped = driven;

    if (type == 0)
    {
        // TUBE: Asymmetric triode grid conduction + warm even-order 2nd harmonics
        const float bias = (is2xMode ? 0.20f : 0.14f) * driveScaled;
        const float shifted = driven + bias;
        const float pos = shifted / (1.0f + 0.65f * std::abs (shifted));
        const float neg = std::tanh (shifted * 0.85f) / 0.85f;
        const float rawTube = (shifted >= 0.0f) ? pos : neg;
        const float biasOffset = bias / (1.0f + 0.65f * std::abs (bias));
        shaped = (rawTube - biasOffset) / preGain;
    }
    else if (type == 1)
    {
        // 73 CLASS-A: Transformer core low-end hysteresis + Class-A odd/even punch
        float& xfmrMem = isLeft ? st.xfmrMemL : st.xfmrMemR;
        const float lfCoeff = std::exp (-2.0f * juce::MathConstants<float>::pi * 45.0f / static_cast<float> (osRate));
        xfmrMem = lfCoeff * xfmrMem + (1.0f - lfCoeff) * driven;

        const float lfGain    = (is2xMode ? 0.36f : 0.28f) * driveScaled;
        const float coreDrive = driven + lfGain * std::tanh (xfmrMem * 1.6f);
        const float asymEven  = 0.05f * driveScaled * (coreDrive * coreDrive) / (1.0f + std::abs (coreDrive));
        const float classA    = std::atan (coreDrive * 1.15f) / 1.15f + asymEven;
        shaped = classA / (preGain * (1.0f + 0.55f * lfGain));
    }
    else if (type == 2)
    {
        // VINTAGE TAPE: Magnetic flux tanh compression + HF head pre-emphasis/de-emphasis
        float& preMem = isLeft ? st.tapePreL : st.tapePreR;
        float& deMem  = isLeft ? st.tapeDeL  : st.tapeDeR;

        const float hfCoeff = std::exp (-2.0f * juce::MathConstants<float>::pi * 9500.0f / static_cast<float> (osRate));
        const float highPart = driven - preMem;
        preMem = hfCoeff * preMem + (1.0f - hfCoeff) * driven;

        const float fluxIn  = driven + (0.38f * driveScaled) * highPart;
        const float fluxSat = std::tanh (fluxIn * 1.12f) / 1.12f;

        const float headCoeff = std::exp (-2.0f * juce::MathConstants<float>::pi
                                          * (24000.0f - 7500.0f * driveScaled) / static_cast<float> (osRate));
        deMem = headCoeff * deMem + (1.0f - headCoeff) * fluxSat;
        shaped = deMem / preGain;
    }
    else if (type == 3)
    {
        // FET (Clean): Crisp Class-A FET output stage
        float& xfmrMem = isLeft ? st.xfmrMemL : st.xfmrMemR;
        const float lfCoeff = std::exp (-2.0f * juce::MathConstants<float>::pi * 75.0f / static_cast<float> (osRate));
        xfmrMem = lfCoeff * xfmrMem + (1.0f - lfCoeff) * driven;

        const float lfGain   = 0.18f * driveScaled;
        const float inScale  = is2xMode ? 1.35f : 1.15f;
        const float fetDrive = driven * inScale + lfGain * std::tanh (xfmrMem * 2.1f);
        float fetOut = 0.0f;
        if (fetDrive >= 0.0f)
        {
            const float clipped = std::tanh (fetDrive * 1.45f) / 1.45f;
            fetOut = clipped - 0.12f * driveScaled * (clipped * clipped * clipped);
        }
        else
        {
            fetOut = fetDrive / std::sqrt (1.0f + 1.35f * fetDrive * fetDrive);
        }
        shaped = fetOut / (preGain * (inScale * 0.75f + 0.25f + 0.50f * lfGain));
    }
    else if (type == 4)
    {
        // DIRTY FET (Lin76-inspired): Strong 2nd-harmonic asymmetry, envelope bias sag,
        // low-end transformer core surge, and sharp positive pinch-off knee (4th-7th grit shelf)
        float& xfmrMem = isLeft ? st.xfmrMemL : st.xfmrMemR;
        float& env     = isLeft ? st.fetEnvL  : st.fetEnvR;

        // 1. Low-end transformer core memory (~110 Hz)
        const float lfCoeff = std::exp (-2.0f * juce::MathConstants<float>::pi * 110.0f / static_cast<float> (osRate));
        xfmrMem = lfCoeff * xfmrMem + (1.0f - lfCoeff) * driven;

        // 2. Fast JFET operating-point envelope follower
        const float absIn   = std::abs (driven);
        const float attCoef = 1.0f - std::exp (-1.0f / (0.0004f * static_cast<float> (osRate)));
        const float relCoef = 1.0f - std::exp (-1.0f / (0.035f  * static_cast<float> (osRate)));
        env += (absIn > env ? attCoef : relCoef) * (absIn - env);

        // 3. Asymmetric bias + LF transformer surge
        const float bias    = (is2xMode ? 0.22f : 0.15f) * driveScaled + 0.09f * driveScaled * std::min (env, 2.0f);
        const float lfGain  = (is2xMode ? 0.34f : 0.24f) * driveScaled;
        const float lfSurge = lfGain * std::tanh (xfmrMem * 2.2f);
        const float inScale = is2xMode ? 1.38f : 1.18f;
        const float v       = driven * inScale + lfSurge + bias;

        float fetOut = 0.0f;
        if (v >= 0.0f)
        {
            // Tighter JFET conduction knee generates the flat 4th-7th harmonic shelf
            const float kPos = 1.55f;
            const float c = std::tanh (v * kPos) / kPos;
            fetOut = c - 0.10f * driveScaled * (c * c * c);
        }
        else
        {
            // Softer Class-A negative swing preserves strong 2nd-harmonic dominance
            const float kNeg = 0.76f;
            fetOut = std::tanh (v * kNeg) / kNeg;
        }

        const float biasOut  = std::tanh (bias * 1.55f) / 1.55f;
        const float normGain = preGain * (inScale * 0.72f + 0.28f + 0.50f * lfGain);
        shaped = (fetOut - biasOut) / normGain;
    }
    else if (type == 5)
    {
        // TRANSFORMER: Dedicated iron core weight, sub/low-mid flux saturation, and smooth HF roll-off
        float& xfmrMem = isLeft ? st.xfmrMemL : st.xfmrMemR;
        float& deMem   = isLeft ? st.tapeDeL  : st.tapeDeR;

        // Heavy low-frequency magnetic flux accumulation (~125 Hz)
        const float lfCoeff = std::exp (-2.0f * juce::MathConstants<float>::pi * 125.0f / static_cast<float> (osRate));
        xfmrMem = lfCoeff * xfmrMem + (1.0f - lfCoeff) * driven;

        const float lfGain    = (is2xMode ? 0.62f : 0.45f) * driveScaled;
        const float fluxBoost = lfGain * std::tanh (xfmrMem * 1.85f);
        const float ironIn    = driven + fluxBoost;

        // Soft magnetic B-H curve with subtle 2nd-harmonic core asymmetry
        const float bhSym  = ironIn / std::sqrt (1.0f + 0.95f * ironIn * ironIn);
        const float bhEven = 0.06f * driveScaled * (ironIn * ironIn) / (1.0f + 1.4f * std::abs (ironIn));
        const float ironSat = bhSym + bhEven;

        // Gentle upper-octave transformer inductance softening
        const float hfRollHz = 26000.0f - 6500.0f * driveScaled;
        const float hfCoeff  = std::exp (-2.0f * juce::MathConstants<float>::pi * hfRollHz / static_cast<float> (osRate));
        deMem = hfCoeff * deMem + (1.0f - hfCoeff) * ironSat;

        shaped = deMem / (preGain * (1.0f + 0.65f * lfGain));
    }
    else if (type == 6)
    {
        // THICK TUBE (Finally v3-inspired): Symmetric odd-harmonic dominance (3rd > 2nd, strong 5th)
        // with warm upper-octave smoothing
        float& deMem = isLeft ? st.tapeDeL : st.tapeDeR;

        const float inScale = is2xMode ? 1.65f : 1.35f;
        const float v = driven * inScale;

        // Symmetric soft-to-firm triode/pentode knee + subtle 2nd-harmonic imbalance (-13 dB below 3rd)
        const float symOdd  = std::tanh (v * 1.35f) / 1.35f;
        const float fifth   = -0.14f * driveScaled * (symOdd * symOdd * symOdd);
        const float tiny2nd = 0.035f * driveScaled * (v * v) / (1.0f + std::abs (v));
        const float rawTube = symOdd + fifth + tiny2nd;

        // Warm bass-preamp upper roll-off
        const float lpHz    = 18000.0f - 5500.0f * driveScaled;
        const float lpCoeff = std::exp (-2.0f * juce::MathConstants<float>::pi * lpHz / static_cast<float> (osRate));
        deMem = lpCoeff * deMem + (1.0f - lpCoeff) * rawTube;

        shaped = deMem / (preGain * (inScale * 0.72f + 0.28f));
    }
    else
    {
        // MOSFET BOOST (Bad Bob-inspired): Extreme single-ended 2nd-harmonic asymmetry
        // + resonant upper-mid presence peak
        float& preMem = isLeft ? st.tapePreL : st.tapePreR;

        // Subtle midrange/presence emphasis feeding the MOSFET gate
        const float midCoeff = std::exp (-2.0f * juce::MathConstants<float>::pi * 4500.0f / static_cast<float> (osRate));
        const float presence = driven - preMem;
        preMem = midCoeff * preMem + (1.0f - midCoeff) * driven;

        const float bias    = (is2xMode ? 0.42f : 0.30f) * driveScaled;
        const float inScale = is2xMode ? 1.45f : 1.20f;
        const float v       = (driven + 0.22f * driveScaled * presence) * inScale + bias;

        float mosOut = 0.0f;
        if (v >= 0.0f)
        {
            // Hard single-ended MOSFET rail compression
            mosOut = std::tanh (v * 1.85f) / 1.85f;
        }
        else
        {
            // Almost linear negative swing -> massive 2nd harmonic (-1 to -3 dBc)
            mosOut = std::tanh (v * 0.55f) / 0.55f;
        }

        const float biasOut = std::tanh (bias * 1.85f) / 1.85f;
        shaped = (mosOut - biasOut) / (preGain * (inScale * 0.68f + 0.32f));
    }

    // Single shared sample-rate-invariant ~3.5 Hz DC blocker
    float& dcIn  = isLeft ? st.dcBlockInL  : st.dcBlockInR;
    float& dcOut = isLeft ? st.dcBlockOutL : st.dcBlockOutR;
    const float dcR = 1.0f - (2.0f * juce::MathConstants<float>::pi * 3.5f / static_cast<float> (osRate));
    const float cleanOut = shaped - dcIn + dcR * dcOut;
    dcIn  = shaped;
    dcOut = cleanOut;

    if (! std::isfinite (cleanOut))
    {
        st.reset();
        return 0.0f;
    }
    return cleanOut;
}

void MapleAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const bool st1On = apvts.getRawParameterValue ("stage1On")->load() > 0.5f;
    const bool st2On = apvts.getRawParameterValue ("stage2On")->load() > 0.5f;
    const bool st3On = apvts.getRawParameterValue ("stage3On")->load() > 0.5f;

    if (st1On && ! prevStageEnabled[0]) stageStates[0].reset();
    if (st2On && ! prevStageEnabled[1]) stageStates[1].reset();
    if (st3On && ! prevStageEnabled[2]) stageStates[2].reset();
    prevStageEnabled = { st1On, st2On, st3On };

    juce::ScopedNoDenormals noDenormals;

    const int numChannels = buffer.getNumChannels();
    const int numSamples  = buffer.getNumSamples();
    if (numChannels == 0 || numSamples == 0)
        return;

    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto* ptr = buffer.getWritePointer (ch);
        for (int i = 0; i < numSamples; ++i)
        {
            if (! std::isfinite (ptr[i]))
                ptr[i] = 0.0f;
            else
                ptr[i] = juce::jlimit (-16.0f, 16.0f, ptr[i]); // +24 dBFS ceiling prevents float32 Inf overflow
        }
    }

    pushPreFftSamples (buffer.getReadPointer (0),
                    numChannels > 1 ? buffer.getReadPointer (1) : nullptr,
                    numChannels,
                    numSamples);

    const int requestedOs = juce::jlimit (0, 2, static_cast<int> (apvts.getRawParameterValue ("oversampling")->load()));
    if (requestedOs != currentOsIndex)
    {
        oversamplers[static_cast<size_t> (currentOsIndex)]->reset();
        lowShelfL.reset();
        lowShelfR.reset();
        highShelfL.reset();
        highShelfR.reset();
        lastFilterRate = -1.0;
        
        currentOsIndex = requestedOs;
        const int factor = 1 << (currentOsIndex + 1);
        const double osRate = baseSampleRate * static_cast<double> (factor);

        oversamplers[static_cast<size_t> (currentOsIndex)]->reset();
        setLatencySamples (static_cast<int> (std::round (
            oversamplers[static_cast<size_t> (currentOsIndex)]->getLatencyInSamples())));

        const double rampSec = 0.015;
        inGainSmoothed.reset (osRate, rampSec);
        outGainSmoothed.reset (osRate, rampSec);
        mixSmoothed.reset (osRate, rampSec);
        for (auto& d : driveSmoothed)
            d.reset (osRate, rampSec);
        for (auto& sm : stageMixSmoothed)
            sm.reset (osRate, rampSec);
    }

    const int factor = 1 << (currentOsIndex + 1);
    const double osRate = baseSampleRate * static_cast<double> (factor);

    // 1x = 0.25x (subtle mastering sheen); 2x = 0.85x (3.4x deeper push into the non-linearities)
    const bool  is2xDrive  = apvts.getRawParameterValue ("drive2x")->load() > 0.5f;
    const float rangeScale = is2xDrive ? 0.85f : 0.25f;

    const float inTrimDb   = apvts.getRawParameterValue ("inTrim")->load();
    const int   st1Type    = static_cast<int> (apvts.getRawParameterValue ("stage1Type")->load());
    const float st1Drive   = (apvts.getRawParameterValue ("stage1Drive")->load() * 0.01f) * rangeScale;
    const int   st2Type    = static_cast<int> (apvts.getRawParameterValue ("stage2Type")->load());
    const float st2Drive   = (apvts.getRawParameterValue ("stage2Drive")->load() * 0.01f) * rangeScale;
    const int   st3Type    = static_cast<int> (apvts.getRawParameterValue ("stage3Type")->load());
    const float st3Drive   = (apvts.getRawParameterValue ("stage3Drive")->load() * 0.01f) * rangeScale;

    const int   eqPos      = static_cast<int> (apvts.getRawParameterValue ("eqPos")->load());
    const float lowFreq    = apvts.getRawParameterValue ("lowFreq")->load();
    const float lowGainDb  = apvts.getRawParameterValue ("lowGain")->load();
    const float highFreq   = apvts.getRawParameterValue ("highFreq")->load();
    const float highGainDb = apvts.getRawParameterValue ("highGain")->load();

    const float outTrimDb  = apvts.getRawParameterValue ("outTrim")->load();
    const float mixPct     = apvts.getRawParameterValue ("mix")->load() * 0.01f;

    inGainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (inTrimDb));
    outGainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (outTrimDb));
    mixSmoothed.setTargetValue (mixPct);
    driveSmoothed[0].setTargetValue (st1Drive);
    driveSmoothed[1].setTargetValue (st2Drive);
    driveSmoothed[2].setTargetValue (st3Drive);
    stageMixSmoothed[0].setTargetValue (st1On ? 1.0f : 0.0f);
    stageMixSmoothed[1].setTargetValue (st2On ? 1.0f : 0.0f);
    stageMixSmoothed[2].setTargetValue (st3On ? 1.0f : 0.0f);

    updateBaxandallFilters (osRate, lowFreq, lowGainDb, highFreq, highGainDb);

    float blockInPeak = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
        blockInPeak = std::max (blockInPeak, buffer.getMagnitude (ch, 0, numSamples));
    meterInDb.store (juce::Decibels::gainToDecibels (blockInPeak, -100.0f));

    auto& activeOs = *oversamplers[static_cast<size_t> (currentOsIndex)];
    juce::dsp::AudioBlock<float> block (buffer);
    auto osBlock = activeOs.processSamplesUp (block);
    const int osSamples = static_cast<int> (osBlock.getNumSamples());

    float* chL = osBlock.getChannelPointer (0);
    float* chR = (numChannels > 1) ? osBlock.getChannelPointer (1) : chL;

    const bool eqActive = (std::abs (lowGainDb) > 0.01f || std::abs (highGainDb) > 0.01f);
    auto applyEqSample = [&] (float& sL, float& sR)
    {
        if (! eqActive)
            return;
        sL = highShelfL.processSample (lowShelfL.processSample (sL));
        if (numChannels > 1)
            sR = highShelfR.processSample (lowShelfR.processSample (sR));
    };

    constexpr float calPadIn   = 0.25118864f; // -12.0 dB internal headroom calibration
    constexpr float calCompOut = 3.98107171f; // +12.0 dB internal makeup compensation

    for (int i = 0; i < osSamples; ++i)
    {
        const float curInGain  = inGainSmoothed.getNextValue();
        const float curOutGain = outGainSmoothed.getNextValue();
        const float curMix     = mixSmoothed.getNextValue();
        const float d1         = driveSmoothed[0].getNextValue();
        const float d2         = driveSmoothed[1].getNextValue();
        const float d3         = driveSmoothed[2].getNextValue();

        const float dryL = chL[i];
        const float dryR = chR[i];

        float wetL = dryL * curInGain * calPadIn;
        float wetR = dryR * curInGain * calPadIn;

        if (eqPos == 0)
            applyEqSample (wetL, wetR);

        const float sm1 = stageMixSmoothed[0].getNextValue();
        if (st1On || sm1 > 0.0f)
        {
            const float satL = processTopologySample (wetL, st1Type, d1, is2xDrive, osRate, stageStates[0], true);
            wetL += sm1 * (satL - wetL);
            if (numChannels > 1)
            {
                const float satR = processTopologySample (wetR, st1Type, d1, is2xDrive, osRate, stageStates[0], false);
                wetR += sm1 * (satR - wetR);
            }
        }

        if (eqPos == 1)
            applyEqSample (wetL, wetR);

        const float sm2 = stageMixSmoothed[1].getNextValue();
        if (st2On || sm2 > 0.0f)
        {
            const float satL = processTopologySample (wetL, st2Type, d2, is2xDrive, osRate, stageStates[1], true);
            wetL += sm2 * (satL - wetL);
            if (numChannels > 1)
            {
                const float satR = processTopologySample (wetR, st2Type, d2, is2xDrive, osRate, stageStates[1], false);
                wetR += sm2 * (satR - wetR);
            }
        }

        if (eqPos == 2)
            applyEqSample (wetL, wetR);

        const float sm3 = stageMixSmoothed[2].getNextValue();
        if (st3On || sm3 > 0.0f)
        {
            const float satL = processTopologySample (wetL, st3Type, d3, is2xDrive, osRate, stageStates[2], true);
            wetL += sm3 * (satL - wetL);
            if (numChannels > 1)
            {
                const float satR = processTopologySample (wetR, st3Type, d3, is2xDrive, osRate, stageStates[2], false);
                wetR += sm3 * (satR - wetR);
            }
        }

        if (eqPos == 3)
            applyEqSample (wetL, wetR);

        wetL *= calCompOut * curOutGain;
        wetR *= calCompOut * curOutGain;

        chL[i] = dryL + curMix * (wetL - dryL);
        if (numChannels > 1)
            chR[i] = dryR + curMix * (wetR - dryR);
    }

    activeOs.processSamplesDown (block);

    bool hadNonFinite = false;
    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto* outPtr = buffer.getWritePointer (ch);
        for (int i = 0; i < numSamples; ++i)
        {
            if (! std::isfinite (outPtr[i]))
            {
                outPtr[i] = 0.0f;
                hadNonFinite = true;
            }
        }
    }

    if (hadNonFinite)
    {
        lowShelfL.reset();
        lowShelfR.reset();
        highShelfL.reset();
        highShelfR.reset();
        for (auto& st : stageStates)
            st.reset();
    }

    pushPostFftSamples (buffer.getReadPointer (0),
                    numChannels > 1 ? buffer.getReadPointer (1) : nullptr,
                    numChannels,
                    numSamples);
    
    float blockOutPeak = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
        blockOutPeak = std::max (blockOutPeak, buffer.getMagnitude (ch, 0, numSamples));
    meterOutDb.store (juce::Decibels::gainToDecibels (blockOutPeak, -100.0f));
}

juce::AudioProcessorEditor* MapleAudioProcessor::createEditor()
{
    return new MapleAudioProcessorEditor (*this);
}

void MapleAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void MapleAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
        presetManager.restoreStateFromXml (*xmlState);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MapleAudioProcessor();
}