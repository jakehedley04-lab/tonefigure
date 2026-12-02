#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Analysis/AnalysisEngine.h"
#include "DSP/ToneChain.h"
#include "DSP/ReferencePlayer.h"
#include "Common/Params.h"

/**
    ToneFigure: compare your mix to a reference track and (optionally) apply
    the safe fixes. The audio thread only does three things:
      1. run the Apply chain (if on),
      2. copy the result into the analysis FIFO,
      3. swap in the reference when A/B listening.
*/
class ToneFigureProcessor : public juce::AudioProcessor
{
public:
    ToneFigureProcessor();
    ~ToneFigureProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ToneFigure"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState& getParameters() noexcept { return apvts; }
    tf::AnalysisEngine& getEngine() noexcept { return engine; }
    float getGainReductionDb() const noexcept { return chain.getGainReductionDb(); }

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    juce::AudioProcessorValueTreeState apvts;
    tf::AnalysisEngine engine;
    tf::ToneChain chain;
    tf::ReferencePlayer refPlayer;

    std::atomic<float>* pApply = nullptr, * pAmount = nullptr, * pEq = nullptr, * pWidth = nullptr,
                      * pComp = nullptr, * pTrim = nullptr, * pAb = nullptr, * pBypass = nullptr;
    juce::LinearSmoothedValue<float> trimGain;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ToneFigureProcessor)
};
