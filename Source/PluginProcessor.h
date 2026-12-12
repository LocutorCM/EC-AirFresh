#pragma once
#include <JuceHeader.h>
#include <array>
#include <memory>

class EC_AIRAudioProcessor : public juce::AudioProcessor
{
public:
    EC_AIRAudioProcessor();
    ~EC_AIRAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;
    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    float getInputLevel() const noexcept { return inputLevel.load(); }
    float getOutputLevel() const noexcept { return outputLevel.load(); }
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    void updateFilters(double processingSampleRate);
    static float smoothEnvelope(float input, float current, float attackCoeff, float releaseCoeff) noexcept;
    static float dynamicBandGain(float envelope, float threshold, float ratio) noexcept;
    static float harmonicResidual(float sample, float drive, float asymmetry) noexcept;

    // 2x oversampling is applied before nonlinear processing to reduce aliasing.
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    std::array<juce::dsp::IIR::Filter<float>, 2> midHighPass;
    std::array<juce::dsp::IIR::Filter<float>, 2> highHighPass;

    std::atomic<float>* midAirParam = nullptr;
    std::atomic<float>* highAirParam = nullptr;
    std::atomic<float>* mixParam = nullptr;
    std::atomic<float>* outputParam = nullptr;
    std::atomic<float>* powerParam = nullptr;
    std::atomic<float>* bypassParam = nullptr;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> midAmountSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> highAmountSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> mixSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outputSmooth;

    std::array<float, 2> midEnvelope {{0.0f, 0.0f}};
    std::array<float, 2> highEnvelope {{0.0f, 0.0f}};
    std::array<float, 2> midTransient {{0.0f, 0.0f}};
    std::array<float, 2> highTransient {{0.0f, 0.0f}};
    float attackCoeff = 0.0f;
    float releaseCoeff = 0.0f;
    float transientReleaseCoeff = 0.0f;
    double processingRate = 88200.0;
    std::atomic<float> inputLevel { 0.0f };
    std::atomic<float> outputLevel { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EC_AIRAudioProcessor)
};
