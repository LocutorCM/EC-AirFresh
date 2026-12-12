#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace
{
constexpr float midCrossoverHz = 3500.0f;
constexpr float highCrossoverHz = 9000.0f;
constexpr float pi = juce::MathConstants<float>::pi;

inline float softPeakSafety(float x) noexcept
{
    const float magnitude = std::abs(x);
    if (magnitude <= 0.96f)
        return x;

    // Smoothly approaches full scale without a hard clipping corner.
    const float limited = 0.96f + 0.04f * std::tanh((magnitude - 0.96f) * 5.0f);
    return std::copysign(limited, x);
}
}

EC_AIRAudioProcessor::EC_AIRAudioProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    midAirParam  = apvts.getRawParameterValue("midAir");
    highAirParam = apvts.getRawParameterValue("highAir");
    mixParam     = apvts.getRawParameterValue("mix");
    outputParam  = apvts.getRawParameterValue("output");
    powerParam   = apvts.getRawParameterValue("power");
    bypassParam  = apvts.getRawParameterValue("bypass");
}

EC_AIRAudioProcessor::~EC_AIRAudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout EC_AIRAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.push_back(std::make_unique<juce::AudioParameterFloat>("midAir", "Mid Air", juce::NormalisableRange<float>(0.0f, 12.0f, 0.01f), 4.8f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("highAir", "High Air", juce::NormalisableRange<float>(0.0f, 12.0f, 0.01f), 8.16f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("mix", "Mix", juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 65.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("output", "Output", juce::NormalisableRange<float>(-12.0f, 12.0f, 0.01f), 6.0f));
    params.push_back(std::make_unique<juce::AudioParameterBool>("power", "Power", true));
    params.push_back(std::make_unique<juce::AudioParameterBool>("bypass", "Bypass", false));
    return { params.begin(), params.end() };
}

void EC_AIRAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    processingRate = sampleRate * 2.0;
    oversampling = std::make_unique<juce::dsp::Oversampling<float>>(
        2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    oversampling->initProcessing(static_cast<size_t>(samplesPerBlock));
    oversampling->reset();

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = processingRate;
    spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock * 2);
    spec.numChannels = 2;

    for (int ch = 0; ch < 2; ++ch)
    {
        midHighPass[(size_t) ch].prepare(spec);
        highHighPass[(size_t) ch].prepare(spec);
        midHighPass[(size_t) ch].reset();
        highHighPass[(size_t) ch].reset();
        midEnvelope[(size_t) ch] = 0.0f;
        highEnvelope[(size_t) ch] = 0.0f;
        midTransient[(size_t) ch] = 0.0f;
        highTransient[(size_t) ch] = 0.0f;
    }

    midAmountSmooth.reset(processingRate, 0.025);
    highAmountSmooth.reset(processingRate, 0.025);
    mixSmooth.reset(processingRate, 0.025);
    outputSmooth.reset(processingRate, 0.025);
    midAmountSmooth.setCurrentAndTargetValue(midAirParam->load() / 12.0f);
    highAmountSmooth.setCurrentAndTargetValue(highAirParam->load() / 12.0f);
    mixSmooth.setCurrentAndTargetValue(mixParam->load() / 100.0f);
    outputSmooth.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(outputParam->load()));

    attackCoeff = std::exp(-1.0f / (0.004f * static_cast<float>(processingRate)));
    releaseCoeff = std::exp(-1.0f / (0.115f * static_cast<float>(processingRate)));
    transientReleaseCoeff = std::exp(-1.0f / (0.035f * static_cast<float>(processingRate)));
    updateFilters(processingRate);
}

void EC_AIRAudioProcessor::updateFilters(double sampleRate)
{
    // Mid Air occupies the band between 3.5 and 9 kHz; High Air starts at 9 kHz.
    for (int ch = 0; ch < 2; ++ch)
    {
        *midHighPass[(size_t) ch].coefficients =
            *juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, midCrossoverHz, 0.7071);
        *highHighPass[(size_t) ch].coefficients =
            *juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, highCrossoverHz, 0.7071);
    }
}

float EC_AIRAudioProcessor::smoothEnvelope(float input, float current,
                                           float attack, float release) noexcept
{
    const float coefficient = input > current ? attack : release;
    return coefficient * current + (1.0f - coefficient) * input;
}

float EC_AIRAudioProcessor::dynamicBandGain(float envelope, float threshold, float ratio) noexcept
{
    if (envelope <= threshold)
        return 1.0f;

    const float over = envelope - threshold;
    const float compressed = threshold + over / ratio;
    return juce::jlimit(0.32f, 1.0f, compressed / juce::jmax(envelope, 1.0e-7f));
}

float EC_AIRAudioProcessor::harmonicResidual(float sample, float drive, float asymmetry) noexcept
{
    // Biased, normalized tanh waveshaping creates a controlled blend of even
    // and odd harmonics. The local linear slope is removed, leaving the
    // nonlinear harmonic component rather than another static EQ boost.
    const float bias = asymmetry * 0.16f;
    const float drivenBias = drive * bias;
    const float normalization = juce::jmax(0.05f,
        std::tanh(drive * (1.0f + bias)) - std::tanh(drivenBias));
    const float shaped = (std::tanh(drive * (sample + bias)) - std::tanh(drivenBias)) / normalization;
    const float t = std::tanh(drivenBias);
    const float linearSlope = drive * (1.0f - t * t) / normalization;
    return shaped - sample * linearSlope;
}

void EC_AIRAudioProcessor::releaseResources()
{
    if (oversampling != nullptr)
        oversampling->reset();
}

bool EC_AIRAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto output = layouts.getMainOutputChannelSet();
    if (output != juce::AudioChannelSet::mono() && output != juce::AudioChannelSet::stereo())
        return false;
    return output == layouts.getMainInputChannelSet();
}

void EC_AIRAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int inputs = getTotalNumInputChannels();
    const int outputs = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int ch = inputs; ch < outputs; ++ch)
        buffer.clear(ch, 0, numSamples);

    float inPeak = 0.0f;
    for (int ch = 0; ch < inputs; ++ch)
    {
        const auto* data = buffer.getReadPointer(ch);
        for (int n = 0; n < numSamples; ++n)
            inPeak = juce::jmax(inPeak, std::abs(data[n]));
    }
    inputLevel.store(inputLevel.load() * 0.82f + juce::jlimit(0.0f, 1.0f, inPeak) * 0.18f);

    const bool bypassed = bypassParam != nullptr && bypassParam->load() > 0.5f;
    const bool powered = powerParam == nullptr || powerParam->load() > 0.5f;
    if (bypassed || !powered || oversampling == nullptr)
    {
        outputLevel.store(outputLevel.load() * 0.82f + juce::jlimit(0.0f, 1.0f, inPeak) * 0.18f);
        return;
    }

    midAmountSmooth.setTargetValue(juce::jlimit(0.0f, 1.0f, midAirParam->load() / 12.0f));
    highAmountSmooth.setTargetValue(juce::jlimit(0.0f, 1.0f, highAirParam->load() / 12.0f));
    mixSmooth.setTargetValue(juce::jlimit(0.0f, 1.0f, mixParam->load() / 100.0f));
    outputSmooth.setTargetValue(juce::Decibels::decibelsToGain(outputParam->load()));

    juce::dsp::AudioBlock<float> hostBlock(buffer);
    auto oversampledBlock = oversampling->processSamplesUp(hostBlock);
    const size_t channels = juce::jmin((size_t) inputs, oversampledBlock.getNumChannels());
    const size_t samples = oversampledBlock.getNumSamples();
    float outPeak = 0.0f;

    for (size_t ch = 0; ch < channels; ++ch)
    {
        auto* data = oversampledBlock.getChannelPointer(ch);
        const size_t stateIndex = juce::jmin(ch, (size_t) 1);
        auto& midFilter = midHighPass[stateIndex];
        auto& highFilter = highHighPass[stateIndex];
        float& midEnv = midEnvelope[stateIndex];
        float& highEnv = highEnvelope[stateIndex];
        float& midFast = midTransient[stateIndex];
        float& highFast = highTransient[stateIndex];

        for (size_t n = 0; n < samples; ++n)
        {
            const float dry = data[n];
            const float midCumulative = midFilter.processSample(dry);
            const float highBand = highFilter.processSample(dry);
            const float midBand = midCumulative - highBand;

            const float midAbs = std::abs(midBand);
            const float highAbs = std::abs(highBand);
            midEnv = smoothEnvelope(midAbs, midEnv, attackCoeff, releaseCoeff);
            highEnv = smoothEnvelope(highAbs, highEnv, attackCoeff, releaseCoeff);
            midFast = smoothEnvelope(midAbs, midFast, attackCoeff, transientReleaseCoeff);
            highFast = smoothEnvelope(highAbs, highFast, attackCoeff, transientReleaseCoeff);

            // Adaptive restraint: sustained density and sharp consonant bursts
            // reduce excitation smoothly instead of pumping or exaggerating sibilance.
            const float midDensity = dynamicBandGain(midEnv, 0.145f, 2.25f);
            const float highDensity = dynamicBandGain(highEnv, 0.082f, 3.0f);
            const float midPeakGuard = dynamicBandGain(midFast, 0.22f, 1.8f);
            const float highPeakGuard = dynamicBandGain(highFast, 0.115f, 2.5f);
            const float midControl = juce::jmin(midDensity, 0.35f + 0.65f * midPeakGuard);
            const float highControl = juce::jmin(highDensity, 0.28f + 0.72f * highPeakGuard);

            const float midAmount = midAmountSmooth.getNextValue();
            const float highAmount = highAmountSmooth.getNextValue();
            const float wet = mixSmooth.getNextValue();
            const float outputGain = outputSmooth.getNextValue();

            // The drive follows the knob, while the harmonic return is kept
            // parallel and level-conscious. Mid emphasizes presence; High adds air.
            const float midDrive = 1.35f + 3.0f * midAmount;
            const float highDrive = 1.45f + 3.65f * highAmount;
            const float midHarmonics = harmonicResidual(midBand, midDrive, 0.42f)
                                     * (midAmount * 3.4f) * midControl;
            const float highHarmonics = harmonicResidual(highBand, highDrive, 0.58f)
                                      * (highAmount * 4.0f) * highControl;

            const float midLift = midBand * (midAmount * 0.82f) * midControl;
            const float highLift = highBand * (highAmount * 0.92f) * highControl;
            const float processed = dry + midLift + highLift + midHarmonics + highHarmonics;
            const float mixed = dry + (processed - dry) * wet;
            data[n] = softPeakSafety(mixed * outputGain);
        }
    }

    oversampling->processSamplesDown(hostBlock);

    for (int ch = 0; ch < outputs; ++ch)
    {
        const auto* data = buffer.getReadPointer(ch);
        for (int n = 0; n < numSamples; ++n)
            outPeak = juce::jmax(outPeak, std::abs(data[n]));
    }
    outputLevel.store(outputLevel.load() * 0.82f + juce::jlimit(0.0f, 1.0f, outPeak) * 0.18f);
}

juce::AudioProcessorEditor* EC_AIRAudioProcessor::createEditor()
{
    return new EC_AIRAudioProcessorEditor(*this);
}

bool EC_AIRAudioProcessor::hasEditor() const { return true; }
const juce::String EC_AIRAudioProcessor::getName() const { return JucePlugin_Name; }
bool EC_AIRAudioProcessor::acceptsMidi() const { return false; }
bool EC_AIRAudioProcessor::producesMidi() const { return false; }
bool EC_AIRAudioProcessor::isMidiEffect() const { return false; }
double EC_AIRAudioProcessor::getTailLengthSeconds() const { return 0.0; }
int EC_AIRAudioProcessor::getNumPrograms() { return 1; }
int EC_AIRAudioProcessor::getCurrentProgram() { return 0; }
const juce::String EC_AIRAudioProcessor::getProgramName(int) { return {}; }
void EC_AIRAudioProcessor::changeProgramName(int, const juce::String&) {}

void EC_AIRAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void EC_AIRAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EC_AIRAudioProcessor();
}
