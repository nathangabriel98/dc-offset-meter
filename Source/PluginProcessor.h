#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include "DCMeter.h"

class DCOffsetMeterProcessor : public juce::AudioProcessor
{
public:
    static constexpr int maxChannels = 2;
    static constexpr int historyRateHz = 20;          // history points per second
    static constexpr int historyLength = 60 * historyRateHz; // 60 s

    DCOffsetMeterProcessor();
    ~DCOffsetMeterProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- thread-safe interface for the editor (values are fractions of full scale) ----
    struct ChannelValues
    {
        std::atomic<float> shortTerm { 0.0f };
        std::atomic<float> integrated { 0.0f };
        std::atomic<float> maxAbsShort { 0.0f };
    };

    std::array<ChannelValues, maxChannels> values;
    std::atomic<int> numActiveChannels { 2 };
    std::atomic<float> integratedSeconds { 0.0f };

    // History ring buffer of short-term values, written by the audio thread.
    std::array<std::array<std::atomic<float>, historyLength>, maxChannels> history;
    std::atomic<int> historyWriteIndex { 0 }; // monotonically increasing

    void requestReset() noexcept { resetRequested.store (true); }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::array<DCMeter, maxChannels> meters;
    std::atomic<bool> resetRequested { false };
    std::atomic<float>* resetOnPlayParam = nullptr;
    bool wasPlaying = false;

    int samplesPerHistoryPoint = 2400;
    int historySampleCounter = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DCOffsetMeterProcessor)
};
