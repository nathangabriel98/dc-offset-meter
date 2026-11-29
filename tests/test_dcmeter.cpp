// DSP test for DCMeter: synthetic signals with known DC component.
#include "DCMeter.h"
#include <cstdio>
#include <cmath>
#include <random>
#include <vector>

static int failures = 0;
static void check (bool ok, const char* what, double value, double limit)
{
    std::printf ("%-58s %s  value=%.3e  limit=%.3e\n", what, ok ? "PASS" : "FAIL", value, limit);
    if (! ok) ++failures;
}

static std::vector<float> makeSignal (double fs, double seconds, double dc, double amp, double f, double noise, unsigned seed = 1)
{
    std::mt19937 rng (seed);
    std::normal_distribution<double> nd (0.0, 1.0);
    const int n = (int) (fs * seconds);
    std::vector<float> x ((size_t) n);
    for (int i = 0; i < n; ++i)
        x[(size_t) i] = (float) (dc + amp * std::sin (2.0 * M_PI * f * i / fs) + noise * nd (rng));
    return x;
}

int main()
{
    const double fs = 48000.0;

    // 1) DC 0.5 % + white noise (sigma 0.1 FS)
    {
        DCMeter m; m.prepare (fs);
        auto x = makeSignal (fs, 20.0, 0.005, 0.0, 0.0, 0.1);
        m.process (x.data(), (int) x.size());
        // White noise has a genuine random mean: sigma_mean = sigma / sqrt(N). Accept 4 sigma.
        const double limInt = 4.0 * 0.1 / std::sqrt ((double) x.size());
        check (std::abs (m.getIntegrated() - 0.005) < limInt, "DC 0.5% + noise: integrated error (4 sigma)", std::abs (m.getIntegrated() - 0.005), limInt);
        // Short-term: noise through the 4-pole low-pass (tau = 0.5 s), sigma_out ~ 2.6e-4.
        check (std::abs (m.getShortTerm() - 0.005) < 1.5e-3, "DC 0.5% + noise: short-term error (4 sigma)", std::abs (m.getShortTerm() - 0.005), 1.5e-3);
    }

    // 2) full-scale 20 Hz sine, no DC: AC leakage
    {
        DCMeter m; m.prepare (fs);
        auto x = makeSignal (fs, 10.0, 0.0, 1.0, 20.0, 0.0);
        m.process (x.data(), (int) x.size());
        check (std::abs (m.getShortTerm()) < 1e-5, "FS 20 Hz sine: short-term leakage (< 0.001 %)", std::abs (m.getShortTerm()), 1e-5);
        check (std::abs (m.getIntegrated()) < 1e-4, "FS 20 Hz sine: integrated leakage (< 0.01 %)", std::abs (m.getIntegrated()), 1e-4);
    }

    // 3) 0.9 FS 35 Hz sine + DC 0.01 %
    {
        DCMeter m; m.prepare (fs);
        auto x = makeSignal (fs, 10.0, 1e-4, 0.9, 35.0, 0.0);
        m.process (x.data(), (int) x.size());
        check (std::abs (m.getShortTerm() - 1e-4) < 1e-6, "0.9 FS 35 Hz sine + DC 0.01 %: short-term error", std::abs (m.getShortTerm() - 1e-4), 1e-6);
        check (std::abs (m.getIntegrated() - 1e-4) < 1e-6, "0.9 FS 35 Hz sine + DC 0.01 %: integrated error", std::abs (m.getIntegrated() - 1e-4), 1e-6);
    }

    // 4) step response: time to reach 99 % of a DC step
    {
        DCMeter m; m.prepare (fs);
        std::vector<float> x ((size_t) fs * 10, 0.01f);
        double t99 = -1.0;
        for (size_t i = 0; i < x.size(); i += 480)
        {
            m.process (x.data() + i, 480);
            if (t99 < 0.0 && m.getShortTerm() >= 0.99 * 0.01)
                t99 = (double) (i + 480) / fs;
        }
        std::printf ("step response: t99 = %.2f s, overshoot = %.2e\n", t99, m.getMaxAbsShortTerm() - 0.01);
        check (t99 > 0.0 && t99 < 6.0, "step response: t99 < 6 s", t99, 6.0);
        check (m.getMaxAbsShortTerm() <= 0.01 + 1e-9, "step response: no overshoot", m.getMaxAbsShortTerm() - 0.01, 1e-9);
    }

    // 5) block-size independence
    {
        DCMeter a, b; a.prepare (fs); b.prepare (fs);
        auto x = makeSignal (fs, 5.0, -0.002, 0.5, 50.0, 0.1, 7);
        a.process (x.data(), (int) x.size());
        for (size_t i = 0; i < x.size(); )
        {
            const int n = (int) std::min<size_t> (137, x.size() - i);
            b.process (x.data() + i, n);
            i += (size_t) n;
        }
        const double d = std::abs (a.getShortTerm() - b.getShortTerm()) + std::abs (a.getIntegrated() - b.getIntegrated());
        check (d < 1e-12, "block-size independence", d, 1e-12);
        check (a.getIntegrated() < 0.0, "negative DC keeps its sign", a.getIntegrated(), 0.0);
    }

    // 6) reset of integrated value
    {
        DCMeter m; m.prepare (fs);
        auto x = makeSignal (fs, 2.0, 0.01, 0.0, 0.0, 0.0);
        m.process (x.data(), (int) x.size());
        m.resetIntegrated();
        auto y = makeSignal (fs, 2.0, -0.003, 0.0, 0.0, 0.0);
        m.process (y.data(), (int) y.size());
        check (std::abs (m.getIntegrated() + 0.003) < 1e-9, "reset: integrated reflects only new signal", std::abs (m.getIntegrated() + 0.003), 1e-9);
        check (std::abs (m.getIntegratedSeconds() - 2.0) < 1e-9, "reset: integration time", m.getIntegratedSeconds(), 2.0);
    }

    std::printf ("\n%s (%d failure(s))\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED", failures);
    return failures == 0 ? 0 : 1;
}
