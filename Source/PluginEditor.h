#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"

namespace Cores
{
    const juce::Colour fundo   { 0xff0a120e };
    const juce::Colour painel  { 0xff101c15 };
    const juce::Colour linha   { 0xff1c3026 };
    const juce::Colour verde   { 0xff2ee59d };
    const juce::Colour verde2  { 0xff9dff5c };
    const juce::Colour texto   { 0xffdcefe5 };
    const juce::Colour mudo    { 0xff6f8f7e };
}

class VerdeLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VerdeLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;
};

class MasterOneEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MasterOneEditor (MasterOneProcessor&);
    ~MasterOneEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void updateSpectrum (bool post, std::array<float, 1024>& smooth);
    void saveSlot (int s);
    void applySlot (int s);

    MasterOneProcessor& proc;
    VerdeLookAndFeel lnf;

    static constexpr int N = 5;
    const char* ids[N]   = { "graves", "brilho", "punch", "largura", "volume" };
    const char* nomes[N] = { "GRAVES", "BRILHO", "PUNCH", "LARGURA", "VOLUME" };
    const char* subs[N]  = { "low-end", "ar / agudos", "cola e ataque", "estereo", "loudness" };

    std::array<juce::Slider, N> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, N> att;

    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, abBtn { "A" }, bypassBtn { "BYPASS" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt;

    juce::dsp::FFT fft { MasterOneProcessor::fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) MasterOneProcessor::fftSize,
                                                 juce::dsp::WindowingFunction<float>::hann };
    std::array<float, 2 * MasterOneProcessor::fftSize> work {};
    std::array<float, 1024> smoothPre {}, smoothPost {};

    float meterL = 0.f, meterR = 0.f, rmsDb = -100.f;
    int cur = 0;
    bool slotInit[2] = { false, false };
    std::array<float, N> slots[2] {};

    juce::Rectangle<float> specArea, meterArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterOneEditor)
};
