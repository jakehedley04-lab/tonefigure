#include "PluginProcessor.h"
#include "UI/ToneFigureEditor.h"

using namespace tf;

juce::AudioProcessorValueTreeState::ParameterLayout ToneFigureProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::apply, 1 }, "Apply", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::amount, 1 }, "Amount",
                                                  NormalisableRange<float> (0.0f, 100.0f, 0.1f), 60.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%")));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::eqOn, 1 }, "EQ On", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::widthOn, 1 }, "Width On", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::compOn, 1 }, "Compression On", true));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::trim, 1 }, "Output Trim",
                                                  NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::abListen, 1 }, "A/B Listen To Reference", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::bypass, 1 }, "Fix Bypass", false));
    return l;
}

ToneFigureProcessor::ToneFigureProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ToneFigureParams", createLayout())
{
    pApply  = apvts.getRawParameterValue (ParamIDs::apply);
    pAmount = apvts.getRawParameterValue (ParamIDs::amount);
    pEq     = apvts.getRawParameterValue (ParamIDs::eqOn);
    pWidth  = apvts.getRawParameterValue (ParamIDs::widthOn);
    pComp   = apvts.getRawParameterValue (ParamIDs::compOn);
    pTrim   = apvts.getRawParameterValue (ParamIDs::trim);
    pAb     = apvts.getRawParameterValue (ParamIDs::abListen);
    pBypass = apvts.getRawParameterValue (ParamIDs::bypass);
}

ToneFigureProcessor::~ToneFigureProcessor() = default;

bool ToneFigureProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    const auto in = layouts.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::stereo())
        return false;
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void ToneFigureProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    chain.prepare (sampleRate);
    refPlayer.prepare (sampleRate);
    trimGain.reset (sampleRate, 0.05);
    trimGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pTrim->load()));
    setLatencySamples (0);
}

void ToneFigureProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    if (n <= 0 || buffer.getNumChannels() < 2)
        return;

    // mono in -> stereo out
    if (numIn == 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);
    else if (numIn == 0)
        buffer.clear();
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, n);

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    // newest fixes from the analysis thread (lock-free)
    if (engine.getFixChannel().update())
        chain.setFixSettings (engine.getFixChannel().current());

    const bool applyOn = pApply->load() > 0.5f;
    engine.setApplyState (applyOn);

    ChainParams p;
    p.active = applyOn && pBypass->load() < 0.5f;
    p.amount = pAmount->load() * 0.01f;
    p.eq = pEq->load() > 0.5f;
    p.width = pWidth->load() > 0.5f;
    p.comp = pComp->load() > 0.5f;
    chain.process (L, R, n, p);

    // the analysis always sees the mix (after Apply, before trim / A/B)
    engine.pushMix (L, R, n, chain.isWet());

    // A/B: swap in the loudness-matched reference
    juce::int64 hostPos = -1;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (pos->getIsPlaying())
                if (auto t = pos->getTimeInSamples())
                    hostPos = std::max<juce::int64> (0, (juce::int64) *t);

    refPlayer.process (L, R, n, engine.getRefAudioForAudioThread(), pAb->load() > 0.5f,
                       juce::Decibels::decibelsToGain (engine.getAbGainDb()),
                       engine.getSectionStartSamples(), engine.getSectionEndSamples(), hostPos);

    // output trim
    trimGain.setTargetValue (juce::Decibels::decibelsToGain (pTrim->load()));
    if (trimGain.isSmoothing())
    {
        for (int i = 0; i < n; ++i)
        {
            const float g = trimGain.getNextValue();
            L[i] *= g; R[i] *= g;
        }
    }
    else if (std::abs (trimGain.getCurrentValue() - 1.0f) > 1.0e-6f)
    {
        buffer.applyGain (0, 0, n, trimGain.getCurrentValue());
        buffer.applyGain (1, 0, n, trimGain.getCurrentValue());
    }
}

juce::AudioProcessorEditor* ToneFigureProcessor::createEditor()
{
    return new ToneFigureEditor (*this);
}

void ToneFigureProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::ValueTree root ("ToneFigureState");
    root.setProperty ("version", 1, nullptr);
    root.appendChild (apvts.copyState(), nullptr);
    root.appendChild (engine.saveState(), nullptr);
    if (auto xml = root.createXml())
        copyXmlToBinary (*xml, dest);
}

void ToneFigureProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr)
        return;
    auto root = juce::ValueTree::fromXml (*xml);
    if (! root.hasType ("ToneFigureState"))
        return;
    auto params = root.getChildWithName (apvts.state.getType());
    if (params.isValid())
        apvts.replaceState (params);
    engine.restoreState (root.getChildWithName ("Reference"));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ToneFigureProcessor();
}
