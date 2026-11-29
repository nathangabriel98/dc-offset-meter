#include "PluginProcessor.h"
#include "PluginEditor.h"

DCOffsetMeterProcessor::DCOffsetMeterProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    resetOnPlayParam = apvts.getRawParameterValue ("resetOnPlay");

    for (auto& ch : history)
        for (auto& v : ch)
            v.store (0.0f);
}

juce::AudioProcessorValueTreeState::ParameterLayout DCOffsetMeterProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "resetOnPlay", 1 }, "Reset on Play", true));
    return layout;
}

bool DCOffsetMeterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();

    if (in != out)
        return false;

    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void DCOffsetMeterProcessor::prepareToPlay (double sampleRate, int)
{
    for (auto& m : meters)
        m.prepare (sampleRate, 0.5);

    samplesPerHistoryPoint = juce::jmax (1, (int) std::round (sampleRate / historyRateHz));
    historySampleCounter = 0;
    wasPlaying = false;
}

void DCOffsetMeterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    // Pass-through: audio is not modified. Only clear surplus output channels.
    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    const int numCh = juce::jmin (numIn, maxChannels);
    numActiveChannels.store (numCh);

    // Reset integrated values on request or at transport start.
    bool doReset = resetRequested.exchange (false);

    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            const bool playing = pos->getIsPlaying();
            if (playing && ! wasPlaying && resetOnPlayParam != nullptr && resetOnPlayParam->load() > 0.5f)
                doReset = true;
            wasPlaying = playing;
        }
    }

    if (doReset)
        for (auto& m : meters)
            m.resetIntegrated();

    // Process in chunks aligned to the history grid.
    int pos = 0;
    while (pos < numSamples)
    {
        const int chunk = juce::jmin (numSamples - pos, samplesPerHistoryPoint - historySampleCounter);

        for (int ch = 0; ch < numCh; ++ch)
            meters[(size_t) ch].process (buffer.getReadPointer (ch, pos), chunk);

        pos += chunk;
        historySampleCounter += chunk;

        if (historySampleCounter >= samplesPerHistoryPoint)
        {
            historySampleCounter = 0;
            const int w = historyWriteIndex.load (std::memory_order_relaxed);
            const int idx = w % historyLength;
            for (int ch = 0; ch < maxChannels; ++ch)
            {
                const int src = juce::jmin (ch, numCh - 1);
                history[(size_t) ch][(size_t) idx].store ((float) meters[(size_t) src].getShortTerm(),
                                                           std::memory_order_relaxed);
            }
            historyWriteIndex.store (w + 1, std::memory_order_release);
        }
    }

    for (int ch = 0; ch < maxChannels; ++ch)
    {
        const auto& m = meters[(size_t) juce::jmin (ch, numCh - 1)];
        values[(size_t) ch].shortTerm.store ((float) m.getShortTerm());
        values[(size_t) ch].integrated.store ((float) m.getIntegrated());
        values[(size_t) ch].maxAbsShort.store ((float) m.getMaxAbsShortTerm());
    }

    integratedSeconds.store ((float) meters[0].getIntegratedSeconds());
}

juce::AudioProcessorEditor* DCOffsetMeterProcessor::createEditor()
{
    return new DCOffsetMeterEditor (*this);
}

void DCOffsetMeterProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void DCOffsetMeterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DCOffsetMeterProcessor();
}
