#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include "Presets.h"

class MasterOneProcessor : public juce::AudioProcessor
{
public:
    static constexpr int fftOrder = 11;
    static constexpr int fftSize  = 1 << fftOrder;

    MasterOneProcessor();
    ~MasterOneProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Master One"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return (int) getPresets().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    void copyHistory (bool post, float* dest) const;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> peakL { 0.f }, peakR { 0.f }, meanSquare { 0.f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void pushHistory (std::array<float, fftSize>& ring, std::atomic<int>& idx,
                      const juce::AudioBuffer<float>& b);

    using Filter    = juce::dsp::IIR::Filter<float>;
    using Coeffs    = juce::dsp::IIR::Coefficients<float>;
    using Duplicator = juce::dsp::ProcessorDuplicator<Filter, Coeffs>;

    Duplicator lowShelf, highShelf;
    juce::dsp::Compressor<float> comp;
    juce::dsp::Gain<float> gain;
    juce::dsp::Limiter<float> limiter;

    std::atomic<float>* pGraves = nullptr;
    std::atomic<float>* pBrilho = nullptr;
    std::atomic<float>* pPunch = nullptr;
    std::atomic<float>* pLargura = nullptr;
    std::atomic<float>* pVolume = nullptr;
    std::atomic<float>* pBypass = nullptr;

    float lastGraves = -1000.f, lastBrilho = -1000.f;
    double sr = 44100.0;
    int currentProgram = 0;

    std::array<float, fftSize> preRing {}, postRing {};
    std::atomic<int> preIdx { 0 }, postIdx { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterOneProcessor)
};
