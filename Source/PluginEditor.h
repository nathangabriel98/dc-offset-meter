#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class DCOffsetMeterEditor : public juce::AudioProcessorEditor,
                            private juce::Timer
{
public:
    explicit DCOffsetMeterEditor (DCOffsetMeterProcessor&);
    ~DCOffsetMeterEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // Thresholds as fractions of full scale (0.01 % and 0.1 %).
    static constexpr double thresholdLow  = 1.0e-4;
    static constexpr double thresholdHigh = 1.0e-3;

private:
    void timerCallback() override;

    void drawHeader (juce::Graphics&, juce::Rectangle<int>);
    void drawChannelRow (juce::Graphics&, juce::Rectangle<int>, int channel, const juce::String& label);
    void drawBar (juce::Graphics&, juce::Rectangle<float>, double shortTerm, double integrated);
    void drawHistory (juce::Graphics&, juce::Rectangle<int>);
    void drawFooterInfo (juce::Graphics&, juce::Rectangle<int>);

    DCOffsetMeterProcessor& proc;

    juce::TextButton resetButton;
    juce::ToggleButton resetOnPlayToggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> resetOnPlayAttachment;

    juce::Rectangle<int> headerArea, rowArea[2], historyArea, footerArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DCOffsetMeterEditor)
};
