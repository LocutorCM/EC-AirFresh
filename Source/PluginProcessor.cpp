#include "PluginProcessor.h"
#include "PluginEditor.h"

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
        midHighPass[ch].prepare(spec);
        highHighPass[ch].prepare(spec);
        midHighPass[ch].reset();
        highHighPass[ch].reset();
        midEnvelope[(size_t) ch] = 0.0f;
        highEnvelope[(size_t) ch] = 0.0f;
    }

    attackCoeff = std::exp(-1.0f / (0.005f * static_cast<float>(processingRate)));
    releaseCoeff = std::exp(-1.0f / (0.090f * static_cast<float>(processingRate)));
    updateFilters(processingRate);
}

void EC_AIRAudioProcessor::updateFilters(double sampleRate)
{
    // The two bands are split at 3.5 kHz and 9 kHz. Mid Air is the
    // difference between these high-pass paths; High Air is the upper band.
    for (int ch = 0; ch < 2; ++ch)
    {
        *midHighPass[(size_t) ch].coefficients =
            *juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 3500.0, 0.7071);
        *highHighPass[(size_t) ch].coefficients =
            *juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 9000.0, 0.7071);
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
    // Soft-knee style downward compression above the threshold. This keeps
    // sharp consonants from jumping forward while preserving quieter air.
    if (envelope <= threshold)
        return 1.0f;
    const float over = envelope - threshold;
    const float compressed = threshold + over / ratio;
    return juce::jlimit(0.45f, 1.0f, compressed / juce::jmax(envelope, 1.0e-6f));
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

    const float mid = midAirParam != nullptr ? midAirParam->load() : 0.0f;
    const float high = highAirParam != nullptr ? highAirParam->load() : 0.0f;
    const float wet = juce::jlimit(0.0f, 1.0f, (mixParam != nullptr ? mixParam->load() : 65.0f) / 100.0f);
    const float outputGain = juce::Decibels::decibelsToGain(outputParam != nullptr ? outputParam->load() : 0.0f);
    const float midAmount = juce::jlimit(0.0f, 1.0f, mid / 12.0f);
    const float highAmount = juce::jlimit(0.0f, 1.0f, high / 12.0f);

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

        for (size_t n = 0; n < samples; ++n)
        {
            const float dry = data[n];
            const float midCumulative = midFilter.processSample(dry);
            const float highBand = highFilter.processSample(dry);
            const float midBand = midCumulative - highBand;

            midEnv = smoothEnvelope(std::abs(midBand), midEnv, attackCoeff, releaseCoeff);
            highEnv = smoothEnvelope(std::abs(highBand), highEnv, attackCoeff, releaseCoeff);

            const float midControl = dynamicBandGain(midEnv, 0.16f, 2.0f);
            const float highControl = dynamicBandGain(highEnv, 0.105f, 2.7f);

            // Parallel dynamic air: independent band amounts, gentle lift,
            // and adaptive restraint on dense high-frequency consonants.
            const float midLift = midBand * (midAmount * 1.65f) * midControl;
            const float highLift = highBand * (highAmount * 2.10f) * highControl;
            const float processed = dry + midLift + highLift;
            const float mixed = dry * (1.0f - wet) + processed * wet;
            const float gained = mixed * outputGain;

            // A smooth safety ceiling avoids abrupt hard clipping.
            const float magnitude = std::abs(gained);\n            if (magnitude > 0.98f)\n            {\n                const float limited = 0.98f + 0.02f * std::tanh((magnitude - 0.98f) * 8.0f);\n                data[n] = std::copysign(limited, gained);\n            }\n            else\n                data[n] = gained;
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
void EC_AIRAudioProcessor::setCurrentProgram(int) {}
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
