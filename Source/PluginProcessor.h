#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "Dsp.h"

class GorgonProcessor : public juce::AudioProcessor
{
public:
    GorgonProcessor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Gorgon"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypass; }

    juce::AudioProcessorValueTreeState apvts;

private:
    void processChunk (juce::AudioBuffer<float>&, int start, int num);
    gorgon::ToneSettings targetTone() const;

    juce::AudioParameterBool* bypass = nullptr;
    std::atomic<float> *pGain, *pLevel, *pCut, *pLow, *pGrind, *pMid, *pMidHz, *pPres,
                       *pGate, *pBlend, *pMode, *pPol, *pLoop;

    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    juce::AudioBuffer<float> wet, dry, loop, delay;
    int delayPos = 0, latency = 0, maxBlock = 0;
    double rate = 48000, osRate = 48000;

    gorgon::ToneSettings tone;
    gorgon::ToneCoeffs coeffs;
    gorgon::ToneChannel channels[2];
    gorgon::Gate gate;
    juce::SmoothedValue<float> level, blend, polarity, active, loopMix;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GorgonProcessor)
};
