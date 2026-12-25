#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

static AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto add = [&l] (const char* id, const char* name, NormalisableRange<float> r, float def, auto text)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([text] (float v, int) { return text (v); })));
    };
    auto tenths = [] (float v) { return String (v, 1); };
    auto dB = [] (float v) { return (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; };
    auto hz = [] (float v) { return v < 1000 ? String (roundToInt (v)) + " Hz" : String (v / 1000, 2) + " kHz"; };
    NormalisableRange<float> cutRange (20, 1500);  cutRange.setSkewForCentre (180);
    NormalisableRange<float> midRange (200, 700);  midRange.setSkewForCentre (375);
    const NormalisableRange<float> eq (-16, 16);

    add ("gain", "Gain", { 0, 10 }, 8.5f, tenths);
    add ("level", "Level", { -40, 12 }, -6, dB);
    add ("cut", "Cut", cutRange, 50, hz);
    add ("blend", "Blend", { 0, 100 }, 0, [] (float v) { return String (roundToInt (v)) + " %"; });
    add ("gate", "Gate", { 0, 10 }, 2.5f, [] (float v) { return v < 0.05f ? String ("Off") : String (v, 1); });
    add ("low", "Low", eq, 14, dB);
    add ("grind", "Grind", eq, 15, dB);
    add ("mid", "Mid", eq, 0, dB);
    add ("midfreq", "Mid Freq", midRange, 400, hz);
    add ("presence", "Presence", eq, 0, dB);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode", StringArray { "Classic", "Modern" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "polarity", 1 }, "Polarity", StringArray { "Normal", "Inverted" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "loop", 1 }, "Loop", StringArray { "Clean", "Return" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

GorgonProcessor::GorgonProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)
                                       .withInput ("Loop Return", AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "Gorgon", makeLayout())
{
    auto p = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pGain = p ("gain");  pLevel = p ("level");  pCut = p ("cut");     pLow = p ("low");
    pGrind = p ("grind"); pMid = p ("mid");     pMidHz = p ("midfreq"); pPres = p ("presence");
    pGate = p ("gate");  pBlend = p ("blend");  pMode = p ("mode");   pPol = p ("polarity");
    pLoop = p ("loop");
    bypass = dynamic_cast<AudioParameterBool*> (apvts.getParameter ("bypass"));
}

bool GorgonProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto mono = AudioChannelSet::mono(), stereo = AudioChannelSet::stereo();
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if ((in != mono && in != stereo) || (out != mono && out != stereo) || in.size() > out.size())
        return false;
    const auto side = l.inputBuses.size() > 1 ? l.getChannelSet (true, 1) : AudioChannelSet::disabled();
    return side.isDisabled() || side == mono || side == stereo;
}

gorgon::ToneSettings GorgonProcessor::targetTone() const
{
    gorgon::ToneSettings t;
    t.gain = pGain->load() / 10;   t.cutHz = pCut->load();
    t.lowDb = pLow->load();        t.grindDb = pGrind->load();
    t.midDb = pMid->load();        t.midHz = pMidHz->load();
    t.presenceDb = pPres->load();  t.modern = pMode->load() > 0.5f ? 1 : 0;
    return t;
}

void GorgonProcessor::prepareToPlay (double sr, int block)
{
    rate = sr;
    maxBlock = jmax (16, block);
    const int order = sr < 60000 ? 3 : sr < 120000 ? 2 : 1;
    osRate = sr * (1 << order);
    os = std::make_unique<dsp::Oversampling<float>> (2, (size_t) order,
            dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    os->initProcessing ((size_t) maxBlock);
    latency = roundToInt (os->getLatencyInSamples());
    setLatencySamples (latency);

    wet.setSize (2, maxBlock);
    dry.setSize (2, maxBlock);
    loop.setSize (2, maxBlock);
    delay.setSize (4, jmax (1, latency));
    gate.prepare (sr);
    for (auto* s : { &level, &blend, &polarity, &active, &loopMix })
        s->reset (sr, 0.02);
    reset();
}

void GorgonProcessor::reset()
{
    if (os == nullptr) return;
    os->reset();
    delay.clear();
    delayPos = 0;
    gate.reset();
    tone = targetTone();
    coeffs.update (osRate, tone);
    for (auto& c : channels) { c.reset(); c.adopt (coeffs); c.snapDrive(); }
    level.setCurrentAndTargetValue (Decibels::decibelsToGain (pLevel->load()));
    blend.setCurrentAndTargetValue (pBlend->load() / 100);
    polarity.setCurrentAndTargetValue (pPol->load() > 0.5f ? -1.0f : 1.0f);
    loopMix.setCurrentAndTargetValue (pLoop->load());
    active.setCurrentAndTargetValue (bypass->get() ? 0.0f : 1.0f);
}

void GorgonProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    if (os == nullptr) return;
    for (int pos = 0; pos < buffer.getNumSamples(); pos += maxBlock)
        processChunk (buffer, pos, jmin (maxBlock, buffer.getNumSamples() - pos));
}

void GorgonProcessor::processChunk (AudioBuffer<float>& buffer, int start, int num)
{
    auto in = getBusBuffer (buffer, true, 0);
    auto out = getBusBuffer (buffer, false, 0);
    const int numIn = in.getNumChannels(), numOut = out.getNumChannels();
    if (numIn == 0 || numOut == 0) return;

    AudioBuffer<float> side;
    if (getBusCount (true) > 1 && getBus (true, 1)->isEnabled())
        side = getBusBuffer (buffer, true, 1);

    for (int ch = 0; ch < 2; ++ch)
    {
        wet.copyFrom (ch, 0, in, jmin (ch, numIn - 1), start, num);
        dry.copyFrom (ch, 0, wet, ch, 0, num);
        if (side.getNumChannels() > 0)
            loop.copyFrom (ch, 0, side, jmin (ch, side.getNumChannels() - 1), start, num);
        else
            loop.clear (ch, 0, num);
    }

    // Vervorming en EQ, overbemonsterd
    dsp::AudioBlock<float> block (wet.getArrayOfWritePointers(), 2, (size_t) num);
    auto up = os->processSamplesUp (block);
    const int n = (int) up.getNumSamples(), factor = n / num, step = 16 * factor;
    const auto target = targetTone();
    const double k = 1 - std::exp (-16 / (0.012 * rate));

    for (int pos = 0; pos < n; pos += step)
    {
        double* cur[] = { &tone.gain, &tone.cutHz, &tone.lowDb, &tone.grindDb, &tone.midDb, &tone.midHz, &tone.presenceDb, &tone.modern };
        const double tgt[] = { target.gain, target.cutHz, target.lowDb, target.grindDb, target.midDb, target.midHz, target.presenceDb, target.modern };
        bool changed = false;
        for (int i = 0; i < 8; ++i)
            if (*cur[i] != tgt[i])
            {
                *cur[i] += k * (tgt[i] - *cur[i]);
                if (std::abs (*cur[i] - tgt[i]) < 1.0e-4) *cur[i] = tgt[i];
                changed = true;
            }
        if (changed) coeffs.update (osRate, tone);
        for (size_t ch = 0; ch < 2; ++ch)
        {
            if (changed) channels[ch].adopt (coeffs);
            channels[ch].process (up.getChannelPointer (ch) + pos, jmin (step, n - pos));
        }
    }
    os->processSamplesDown (block);

    // Loop, gate en volume
    level.setTargetValue (Decibels::decibelsToGain (pLevel->load()));
    blend.setTargetValue (pBlend->load() / 100);
    polarity.setTargetValue (pPol->load() > 0.5f ? -1.0f : 1.0f);
    loopMix.setTargetValue (pLoop->load());
    active.setTargetValue (bypass->get() ? 0.0f : 1.0f);
    const float g = pGate->load();
    gate.setThresholdDb (-78 + 5.5 * g, g >= 0.05f);

    for (int i = 0; i < num; ++i)
    {
        const float lv = level.getNextValue(), bl = blend.getNextValue(), po = polarity.getNextValue();
        const float ac = active.getNextValue(), lm = loopMix.getNextValue();
        const float wetGain = std::cos (bl * MathConstants<float>::halfPi);
        const float dryGain = std::sin (bl * MathConstants<float>::halfPi) * po;
        const float dL = dry.getSample (0, i), dR = dry.getSample (1, i);
        const float gt = (float) gate.process (std::abs (dL) > std::abs (dR) ? dL : dR);

        for (int ch = 0; ch < 2; ++ch)
        {
            // Droog signaal en loop even laat als het vervormde signaal
            float d = dry.getSample (ch, i), r = loop.getSample (ch, i);
            if (latency > 0)
            {
                std::swap (d, *delay.getWritePointer (ch, delayPos));
                std::swap (r, *delay.getWritePointer (ch + 2, delayPos));
            }
            if (ch >= numOut) continue;
            const float parallel = d + lm * (r - d);
            const float fx = (wet.getSample (ch, i) * wetGain + parallel * dryGain) * gt * lv;
            out.setSample (ch, start + i, d + ac * (fx - d));
        }
        if (latency > 0 && ++delayPos >= latency) delayPos = 0;
    }
}

void GorgonProcessor::getStateInformation (MemoryBlock& mb)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, mb);
}

void GorgonProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* GorgonProcessor::createEditor() { return new GorgonEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GorgonProcessor(); }
