#pragma once
// DC offset measurement for one audio channel. Header-only, no JUCE dependency.
//
// Two estimators of the DC component x_DC of a signal x[n] (full scale = 1.0):
//
//  1) Short-term: x[n] filtered by a cascade of four identical one-pole low-pass
//     filters with time constant tau per stage,
//         y_k[n] = y_k[n-1] + a * (y_{k-1}[n] - y_k[n-1]),  a = 1 - exp(-1 / (tau * fs)),
//     with y_0 = x. The fourth-order roll-off suppresses AC leakage:
//     for tau = 0.5 s the residual of a full-scale 20 Hz sine is below 1e-7 FS
//     (1e-5 %). The step response has no overshoot and settles within about 10 * tau.
//
//  2) Integrated: arithmetic mean of all samples since the last reset,
//         x_int = (1 / N) * sum_{n=1..N} x[n].
//     This is the reference value for a complete track.
//
// All values are fractions of full scale; multiply by 100 for percent.

#include <cmath>
#include <cstdint>

class DCMeter
{
public:
    static constexpr int numStages = 4;

    void prepare (double sampleRate, double tauSeconds = 0.5)
    {
        fs = sampleRate;
        a  = 1.0 - std::exp (-1.0 / (tauSeconds * sampleRate));
        resetAll();
    }

    void resetAll()
    {
        for (auto& s : stage) s = 0.0;
        resetIntegrated();
    }

    // Resets the integrated mean and the short-term maximum, keeps the short-term filter running.
    void resetIntegrated()
    {
        sum = 0.0;
        count = 0;
        maxAbsShort = 0.0;
    }

    void process (const float* x, int numSamples) noexcept
    {
        double s0 = stage[0], s1 = stage[1], s2 = stage[2], s3 = stage[3];
        double acc = 0.0;
        double peak = maxAbsShort;

        for (int n = 0; n < numSamples; ++n)
        {
            const double v = (double) x[n];
            acc += v;
            s0 += a * (v  - s0);
            s1 += a * (s0 - s1);
            s2 += a * (s1 - s2);
            s3 += a * (s2 - s3);
            const double m = std::abs (s3);
            if (m > peak) peak = m;
        }

        stage[0] = s0; stage[1] = s1; stage[2] = s2; stage[3] = s3;
        sum += acc;
        count += (std::int64_t) numSamples;
        maxAbsShort = peak;
    }

    double getShortTerm() const noexcept      { return stage[numStages - 1]; }
    double getIntegrated() const noexcept     { return count > 0 ? sum / (double) count : 0.0; }
    double getMaxAbsShortTerm() const noexcept { return maxAbsShort; }
    double getIntegratedSeconds() const noexcept { return fs > 0.0 ? (double) count / fs : 0.0; }

private:
    double fs = 0.0;
    double a = 0.0;
    double stage[numStages] { 0.0, 0.0, 0.0, 0.0 };
    double sum = 0.0;
    std::int64_t count = 0;
    double maxAbsShort = 0.0;
};
