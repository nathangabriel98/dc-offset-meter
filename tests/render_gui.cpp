// Offline GUI render: feed synthetic audio, snapshot the editor to PNG.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <random>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double dcL = argc > 1 ? atof (argv[1]) : 0.0008;
    const double dcR = argc > 2 ? atof (argv[2]) : -0.003;
    const char* out = argc > 3 ? argv[3] : "gui.png";
    const double driftR = argc > 4 ? atof (argv[4]) : 0.0;

    DCOffsetMeterProcessor proc;
    const double fs = 48000.0; const int bs = 512;
    proc.setPlayConfigDetails (2, 2, fs, bs);
    proc.prepareToPlay (fs, bs);
    juce::AudioBuffer<float> buf (2, bs);
    juce::MidiBuffer midi;
    std::mt19937 rng (3); std::normal_distribution<double> nd (0, 1);
    long n = 0;
    const int blocks = (int) (45.0 * fs / bs);
    for (int b = 0; b < blocks; ++b)
    {
        for (int i = 0; i < bs; ++i, ++n)
        {
            const double t = n / fs;
            const double env = 0.5 + 0.5 * std::sin (2 * M_PI * 0.07 * t);
            buf.setSample (0, i, (float) (dcL + 0.4 * env * std::sin (2 * M_PI * 55 * t) + 0.05 * nd (rng)));
            const double drift = driftR * std::sin (2 * M_PI * 0.05 * t);
            buf.setSample (1, i, (float) (dcR + drift + 0.4 * env * std::sin (2 * M_PI * 61 * t) + 0.05 * nd (rng)));
        }
        proc.processBlock (buf, midi);
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditorIfNeeded());
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile (out);
    f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat png; png.writeImageToStream (img, os);
    proc.editorBeingDeleted (ed.get());
    ed.reset();
    return 0;
}
