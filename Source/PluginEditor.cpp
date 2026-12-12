#include "PluginEditor.h"

using namespace Cores;

// ---------------------------------------------------------------- LookAndFeel
VerdeLookAndFeel::VerdeLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, painel.brighter (0.05f));
    setColour (juce::ComboBox::outlineColourId, linha);
    setColour (juce::ComboBox::textColourId, texto);
    setColour (juce::ComboBox::arrowColourId, verde);
    setColour (juce::PopupMenu::backgroundColourId, painel);
    setColour (juce::PopupMenu::textColourId, texto);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, verde.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, texto);
    setColour (juce::Slider::textBoxTextColourId, texto);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TextButton::textColourOffId, texto);
    setColour (juce::TextButton::textColourOnId, fundo);
}

void VerdeLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float start, float end, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (8.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const juce::PathStrokeType st (9.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    juce::Path track;
    track.addCentredArc (c.x, c.y, r, r, 0.f, start, end, true);
    g.setColour (linha);
    g.strokePath (track, st);

    const float ang = start + pos * (end - start);
    juce::Path val;
    val.addCentredArc (c.x, c.y, r, r, 0.f, start, ang, true);
    g.setGradientFill (juce::ColourGradient (verde, b.getX(), b.getBottom(),
                                             verde2, b.getRight(), b.getY(), false));
    g.strokePath (val, st);

    const float ri = r * 0.68f;
    g.setColour (juce::Colour (0xff0c1712));
    g.fillEllipse (c.x - ri, c.y - ri, ri * 2.f, ri * 2.f);
    g.setColour (linha.brighter (0.2f));
    g.drawEllipse (c.x - ri, c.y - ri, ri * 2.f, ri * 2.f, 1.5f);

    const float a = r * 0.22f, bb = r * 0.58f;
    g.setColour (texto);
    g.drawLine (c.x + a * std::sin (ang), c.y - a * std::cos (ang),
                c.x + bb * std::sin (ang), c.y - bb * std::cos (ang), 3.f);
}

void VerdeLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& btn, const juce::Colour&,
                                             bool highlighted, bool)
{
    auto b = btn.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = btn.getToggleState();
    g.setColour (on ? verde : painel.brighter (0.05f));
    g.fillRoundedRectangle (b, 8.f);
    g.setColour (highlighted ? verde : linha);
    g.drawRoundedRectangle (b, 8.f, 1.f);
}

// ---------------------------------------------------------------- Editor
MasterOneEditor::MasterOneEditor (MasterOneProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    setSize (900, 540);

    for (int i = 0; i < N; ++i)
    {
        auto& k = knobs[(size_t) i];
        k.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        k.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 20);
        k.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                               juce::MathConstants<float>::pi * 2.8f, true);
        k.setTextValueSuffix (" %");
        k.setNumDecimalPlacesToDisplay (0);
        k.setDoubleClickReturnValue (true, 50.0);
        k.setLookAndFeel (&lnf);
        addAndMakeVisible (k);
        att[(size_t) i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
                              proc.apvts, ids[i], k);
    }

    const auto& all = getPresets();
    for (size_t i = 0; i < all.size(); ++i)
        presetBox.addItem (juce::String (all[i].name), (int) i + 1);
    presetBox.setTextWhenNothingSelected ("Escolha um preset");
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    prevBtn.onClick = [this]
    {
        const int n = proc.getNumPrograms();
        const int id = presetBox.getSelectedId();
        presetBox.setSelectedId (id <= 1 ? n : id - 1, juce::sendNotificationAsync);
    };
    nextBtn.onClick = [this]
    {
        const int n = proc.getNumPrograms();
        const int id = presetBox.getSelectedId();
        presetBox.setSelectedId (id >= n || id == 0 ? 1 : id + 1, juce::sendNotificationAsync);
    };
    addAndMakeVisible (prevBtn);
    addAndMakeVisible (nextBtn);

    abBtn.onClick = [this]
    {
        saveSlot (cur);
        cur ^= 1;
        if (slotInit[cur]) applySlot (cur);
        abBtn.setButtonText (cur ? "B" : "A");
    };
    addAndMakeVisible (abBtn);

    bypassBtn.setClickingTogglesState (true);
    addAndMakeVisible (bypassBtn);
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
                    proc.apvts, "bypass", bypassBtn);

    startTimerHz (30);
}

MasterOneEditor::~MasterOneEditor()
{
    stopTimer();
    for (auto& k : knobs) k.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void MasterOneEditor::saveSlot (int s)
{
    for (int i = 0; i < N; ++i)
        slots[s][(size_t) i] = proc.apvts.getRawParameterValue (ids[i])->load();
    slotInit[s] = true;
}

void MasterOneEditor::applySlot (int s)
{
    for (int i = 0; i < N; ++i)
        if (auto* prm = proc.apvts.getParameter (ids[i]))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 (slots[s][(size_t) i]));
            prm->endChangeGesture();
        }
}

void MasterOneEditor::updateSpectrum (bool post, std::array<float, 1024>& smooth)
{
    constexpr int fs = MasterOneProcessor::fftSize;
    proc.copyHistory (post, work.data());
    std::fill (work.begin() + fs, work.end(), 0.f);
    window.multiplyWithWindowingTable (work.data(), (size_t) fs);
    fft.performFrequencyOnlyForwardTransform (work.data());
    for (size_t i = 0; i < 1024; ++i)
    {
        const float db = juce::Decibels::gainToDecibels (work[i]) - 54.f;
        smooth[i] = smooth[i] * 0.75f + db * 0.25f;
    }
}

void MasterOneEditor::timerCallback()
{
    updateSpectrum (false, smoothPre);
    updateSpectrum (true, smoothPost);

    const float pl = proc.peakL.exchange (0.f), pr = proc.peakR.exchange (0.f);
    meterL = std::max (pl, meterL * 0.88f);
    meterR = std::max (pr, meterR * 0.88f);
    const float ms = proc.meanSquare.load();
    const float db = ms > 1.0e-10f ? 10.f * std::log10 (ms) : -100.f;
    rmsDb = rmsDb * 0.9f + db * 0.1f;
    repaint();
}

void MasterOneEditor::resized()
{
    auto r = getLocalBounds().reduced (16);
    auto top = r.removeFromTop (40);
    bypassBtn.setBounds (top.removeFromRight (90));
    top.removeFromRight (8);
    abBtn.setBounds (top.removeFromRight (44));
    top.removeFromRight (8);
    top.removeFromLeft (190);
    prevBtn.setBounds (top.removeFromLeft (36));
    top.removeFromLeft (6);
    nextBtn.setBounds (top.removeFromRight (36).withTrimmedLeft (0));
    top.removeFromRight (6);
    presetBox.setBounds (top);

    r.removeFromTop (12);
    auto right = r.removeFromRight (150);
    r.removeFromRight (12);
    meterArea = right.toFloat();

    specArea = r.removeFromTop (230).toFloat();
    r.removeFromTop (14);

    const int w = r.getWidth() / N;
    for (int i = 0; i < N; ++i)
    {
        auto cell = r.removeFromLeft (w);
        cell.removeFromBottom (34);          // espaco dos rotulos
        knobs[(size_t) i].setBounds (cell.withTrimmedTop (4));
    }
}

void MasterOneEditor::paint (juce::Graphics& g)
{
    g.fillAll (fundo);
    g.setColour (painel);
    g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (6.f), 14.f);

    g.setColour (verde);
    g.setFont (juce::Font (juce::FontOptions (18.f, juce::Font::bold)));
    g.drawText ("MASTER ONE", 26, 18, 180, 36, juce::Justification::centredLeft);

    // ---- espectro
    g.setColour (juce::Colour (0xff0b140f));
    g.fillRoundedRectangle (specArea, 10.f);
    g.setColour (linha);
    g.drawRoundedRectangle (specArea, 10.f, 1.f);

    const auto sa = specArea.reduced (8.f);
    g.setFont (10.f);
    for (int i = 1; i < 5; ++i)
    {
        const float yy = sa.getY() + sa.getHeight() * (float) i / 5.f;
        g.setColour (linha.withAlpha (0.6f));
        g.drawHorizontalLine ((int) yy, sa.getX(), sa.getRight());
    }
    const std::pair<float, const char*> marks[] = { { 50, "50" }, { 100, "100" }, { 500, "500" },
                                                   { 1000, "1k" }, { 5000, "5k" }, { 10000, "10k" } };
    const float lo = std::log10 (20.f), hi = std::log10 (20000.f);
    for (auto& m : marks)
    {
        const float xx = sa.getX() + sa.getWidth() * (std::log10 (m.first) - lo) / (hi - lo);
        g.setColour (linha.withAlpha (0.6f));
        g.drawVerticalLine ((int) xx, sa.getY(), sa.getBottom());
        g.setColour (mudo);
        g.drawText (m.second, (int) xx + 3, (int) sa.getBottom() - 14, 34, 12, juce::Justification::left);
    }

    const float sr = (float) juce::jmax (8000.0, proc.getSampleRate());
    auto makePath = [&] (const std::array<float, 1024>& d, bool fill)
    {
        juce::Path p;
        bool started = false;
        float lastX = sa.getX();
        for (int i = 2; i < 1024; ++i)
        {
            const float f = (float) i * sr / (float) MasterOneProcessor::fftSize;
            if (f < 20.f || f > 20000.f) continue;
            const float xx = sa.getX() + sa.getWidth() * (std::log10 (f) - lo) / (hi - lo);
            const float lv = juce::jlimit (0.f, 1.f, (d[(size_t) i] + 100.f) / 90.f);
            const float yy = sa.getBottom() - lv * sa.getHeight();
            if (! started) { p.startNewSubPath (xx, yy); started = true; }
            else p.lineTo (xx, yy);
            lastX = xx;
        }
        if (fill && started)
        {
            p.lineTo (lastX, sa.getBottom());
            p.lineTo (sa.getX(), sa.getBottom());
            p.closeSubPath();
        }
        return p;
    };

    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (specArea.toNearestInt());
        g.setColour (juce::Colour (0xff4f6b5c));
        g.strokePath (makePath (smoothPre, false), juce::PathStrokeType (1.5f));
        g.setGradientFill (juce::ColourGradient (verde.withAlpha (0.45f), 0.f, sa.getY(),
                                                 verde.withAlpha (0.0f), 0.f, sa.getBottom(), false));
        g.fillPath (makePath (smoothPost, true));
        g.setColour (verde);
        g.strokePath (makePath (smoothPost, false), juce::PathStrokeType (2.f));
    }

    g.setColour (mudo);
    g.setFont (11.f);
    g.drawText ("Original", (int) specArea.getX() + 14, (int) specArea.getY() + 8, 70, 14, juce::Justification::left);
    g.setColour (verde);
    g.drawText ("Masterizado", (int) specArea.getX() + 84, (int) specArea.getY() + 8, 90, 14, juce::Justification::left);

    // ---- rotulos dos knobs
    for (int i = 0; i < N; ++i)
    {
        auto kb = knobs[(size_t) i].getBounds();
        g.setColour (texto);
        g.setFont (juce::Font (juce::FontOptions (13.f, juce::Font::bold)));
        g.drawText (nomes[i], kb.getX(), kb.getBottom() + 4, kb.getWidth(), 16, juce::Justification::centred);
        g.setColour (mudo);
        g.setFont (11.f);
        g.drawText (subs[i], kb.getX(), kb.getBottom() + 19, kb.getWidth(), 14, juce::Justification::centred);
    }

    // ---- medidores
    auto mr = meterArea.reduced (10.f, 0.f);
    g.setColour (mudo);
    g.setFont (11.f);
    g.drawText ("SAIDA", mr.removeFromTop (16).toNearestInt(), juce::Justification::centred);
    auto bars = mr.removeFromTop (200.f);
    const float bw = 30.f;
    const float gap = 14.f;
    const float x0 = bars.getCentreX() - bw - gap * 0.5f;
    const float vals[2] = { meterL, meterR };
    for (int c = 0; c < 2; ++c)
    {
        juce::Rectangle<float> bar (x0 + (float) c * (bw + gap), bars.getY(), bw, bars.getHeight());
        g.setColour (juce::Colour (0xff0b140f));
        g.fillRoundedRectangle (bar, 5.f);
        const float db = juce::Decibels::gainToDecibels (vals[c], -60.f);
        const float lv = juce::jlimit (0.f, 1.f, (db + 60.f) / 60.f);
        auto fillR = bar.withTop (bar.getBottom() - lv * bar.getHeight());
        g.setColour (lv > 0.97f ? juce::Colour (0xffff4d5e) : lv > 0.85f ? juce::Colour (0xffffb020) : verde);
        g.fillRoundedRectangle (fillR, 5.f);
        g.setColour (linha);
        g.drawRoundedRectangle (bar, 5.f, 1.f);
    }
    g.setColour (texto);
    g.setFont (juce::Font (juce::FontOptions (26.f, juce::Font::bold)));
    g.drawText (juce::String (rmsDb, 1), mr.removeFromTop (44.f).toNearestInt(), juce::Justification::centred);
    g.setColour (mudo);
    g.setFont (11.f);
    g.drawText ("RMS dB", mr.removeFromTop (16.f).toNearestInt(), juce::Justification::centred);
}
