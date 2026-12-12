#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout MasterOneProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    const char* ids[]   = { "graves", "brilho", "punch", "largura", "volume" };
    const char* nomes[] = { "Graves", "Brilho", "Punch", "Largura", "Volume" };
    for (int i = 0; i < 5; ++i)
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids[i], 1 }, nomes[i],
                                                      NormalisableRange<float> (0.f, 100.f, 0.1f), 50.f));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

MasterOneProcessor::MasterOneProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pGraves  = apvts.getRawParameterValue ("graves");
    pBrilho  = apvts.getRawParameterValue ("brilho");
    pPunch   = apvts.getRawParameterValue ("punch");
    pLargura = apvts.getRawParameterValue ("largura");
    pVolume  = apvts.getRawParameterValue ("volume");
    pBypass  = apvts.getRawParameterValue ("bypass");
}

bool MasterOneProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void MasterOneProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };

    lowShelf.state  = Coeffs::makeLowShelf  (sr, 120.0, 0.7f, 1.0f);
    highShelf.state = Coeffs::makeHighShelf (sr, 8000.0, 0.7f, 1.0f);
    lowShelf.prepare (spec);
    highShelf.prepare (spec);

    comp.prepare (spec);
    comp.setAttack (25.f);
    comp.setRelease (140.f);

    gain.prepare (spec);
    gain.setRampDurationSeconds (0.05);

    limiter.prepare (spec);
    limiter.setThreshold (-0.3f);
    limiter.setRelease (100.f);

    lastGraves = lastBrilho = -1000.f;
}

void MasterOneProcessor::pushHistory (std::array<float, fftSize>& ring, std::atomic<int>& idx,
                                      const juce::AudioBuffer<float>& b)
{
    int w = idx.load();
    const float* l = b.getReadPointer (0);
    const float* r = b.getNumChannels() > 1 ? b.getReadPointer (1) : l;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        ring[(size_t) w] = 0.5f * (l[i] + r[i]);
        w = (w + 1) & (fftSize - 1);
    }
    idx.store (w);
}

void MasterOneProcessor::copyHistory (bool post, float* dest) const
{
    const auto& ring = post ? postRing : preRing;
    const int w = (post ? postIdx : preIdx).load();
    for (int k = 0; k < fftSize; ++k)
        dest[k] = ring[(size_t) ((w + k) & (fftSize - 1))];
}

void MasterOneProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2) return;

    pushHistory (preRing, preIdx, buffer);

    if (pBypass->load() < 0.5f)
    {
        const float g = pGraves->load(), b = pBrilho->load(), p = pPunch->load();
        const float w = pLargura->load(), v = pVolume->load();

        if (std::abs (g - lastGraves) > 0.01f)
        {
            *lowShelf.state = *Coeffs::makeLowShelf (sr, 120.0, 0.7f,
                                  juce::Decibels::decibelsToGain ((g - 50.f) / 50.f * 6.f));
            lastGraves = g;
        }
        if (std::abs (b - lastBrilho) > 0.01f)
        {
            *highShelf.state = *Coeffs::makeHighShelf (sr, 8000.0, 0.7f,
                                   juce::Decibels::decibelsToGain ((b - 50.f) / 50.f * 6.f));
            lastBrilho = b;
        }

        comp.setThreshold (juce::jmap (p, 0.f, 100.f, 0.f, -24.f));
        comp.setRatio (juce::jmap (p, 0.f, 100.f, 1.5f, 4.f));
        gain.setGainDecibels ((v - 50.f) / 50.f * 9.f + p / 100.f * 4.f);

        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> ctx (block);

        lowShelf.process (ctx);
        highShelf.process (ctx);
        comp.process (ctx);

        // Largura (mid/side)
        const float wf = w / 50.f;
        auto* L = buffer.getWritePointer (0);
        auto* R = buffer.getWritePointer (1);
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (L[i] + R[i]);
            const float s = 0.5f * (L[i] - R[i]) * wf;
            L[i] = m + s;
            R[i] = m - s;
        }

        gain.process (ctx);
        limiter.process (ctx);
    }

    pushHistory (postRing, postIdx, buffer);

    // medidores
    float pl = 0.f, pr = 0.f, ms = 0.f;
    auto* L = buffer.getReadPointer (0);
    auto* R = buffer.getReadPointer (1);
    for (int i = 0; i < n; ++i)
    {
        pl = std::max (pl, std::abs (L[i]));
        pr = std::max (pr, std::abs (R[i]));
        const float m = 0.5f * (L[i] + R[i]);
        ms += m * m;
    }
    if (pl > peakL.load()) peakL.store (pl);
    if (pr > peakR.load()) peakR.store (pr);
    meanSquare.store (ms / (float) n);
}

void MasterOneProcessor::setCurrentProgram (int index)
{
    const auto& all = getPresets();
    if (index < 0 || index >= (int) all.size()) return;
    currentProgram = index;
    const auto& p = all[(size_t) index];
    const float vals[5] = { p.graves, p.brilho, p.punch, p.largura, p.volume };
    const char* ids[5]  = { "graves", "brilho", "punch", "largura", "volume" };
    for (int i = 0; i < 5; ++i)
        if (auto* prm = apvts.getParameter (ids[i]))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 (vals[i]));
            prm->endChangeGesture();
        }
}

const juce::String MasterOneProcessor::getProgramName (int index)
{
    const auto& all = getPresets();
    if (index < 0 || index >= (int) all.size()) return {};
    return juce::String (all[(size_t) index].name);
}

void MasterOneProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void MasterOneProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* MasterOneProcessor::createEditor() { return new MasterOneEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MasterOneProcessor(); }
