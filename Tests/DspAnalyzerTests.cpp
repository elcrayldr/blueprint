#include "DSP/ChannelDspAnalyzer.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>

using namespace cray::blueprint::dsp;

namespace
{
constexpr float kPi = 3.14159265358979323846f;

bool expect(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "[FAIL] " << message << "\n";
        return false;
    }
    return true;
}

void feedSine(ChannelDspAnalyzer& analyzer, double sampleRate, float freqHz, float ampL, float ampR, double durationSec)
{
    const int totalSamples = static_cast<int>(sampleRate * durationSec);
    constexpr int blockSize = 512;
    std::vector<float> bufL(blockSize);
    std::vector<float> bufR(blockSize);

    int pos = 0;
    while (pos < totalSamples)
    {
        const int n = std::min(blockSize, totalSamples - pos);
        for (int i = 0; i < n; ++i)
        {
            const float phase = 2.0f * kPi * freqHz * static_cast<float>(pos + i) / static_cast<float>(sampleRate);
            const float s = std::sin(phase);
            bufL[static_cast<size_t>(i)] = ampL * s;
            bufR[static_cast<size_t>(i)] = ampR * s;
        }
        analyzer.processBlock(bufL.data(), bufR.data(), n);
        pos += n;
    }
}


void feedMonoSine(ChannelDspAnalyzer& analyzer, double sampleRate, float freqHz, float amplitude, double durationSec)
{
    const int totalSamples = static_cast<int>(sampleRate * durationSec);
    constexpr int blockSize = 512;
    std::vector<float> buf(blockSize);
    int pos = 0;
    while (pos < totalSamples)
    {
        const int n = std::min(blockSize, totalSamples - pos);
        for (int i = 0; i < n; ++i)
        {
            const float phase = 2.0f * kPi * freqHz * static_cast<float>(pos + i) / static_cast<float>(sampleRate);
            buf[static_cast<size_t>(i)] = amplitude * std::sin(phase);
        }
        analyzer.processBlock(buf.data(), nullptr, n);
        pos += n;
    }
}

void feedSilence(ChannelDspAnalyzer& analyzer, double sampleRate, double durationSec)
{
    const int totalSamples = static_cast<int>(sampleRate * durationSec);
    constexpr int blockSize = 512;
    std::vector<float> zeros(blockSize, 0.0f);

    int pos = 0;
    while (pos < totalSamples)
    {
        const int n = std::min(blockSize, totalSamples - pos);
        analyzer.processBlock(zeros.data(), zeros.data(), n);
        pos += n;
    }
}

bool testSampleRateConsistencyAndLufs()
{
    bool ok = true;
    const float amp = std::pow(10.0f, -14.0f / 20.0f); // -14 dBFS peak
    const std::array<double, 4> rates { 44100.0, 48000.0, 88200.0, 96000.0 };

    float refLufs = 0.0f;
    for (size_t idx = 0; idx < rates.size(); ++idx)
    {
        ChannelDspAnalyzer analyzer;
        analyzer.prepare(rates[idx]);
        feedSine(analyzer, rates[idx], 1000.0f, amp, amp, 3.5);
        const auto m = analyzer.getMetrics();

        ok &= expect(std::abs(m.peakDb - (-14.0f)) < 0.15f, "Peak should be -14 dBFS");
        ok &= expect(std::abs(m.activeRmsDb - (-17.01f)) < 0.25f, "Active RMS should be -17.01 dBFS");
        ok &= expect(std::abs(m.crestFactorDb - 3.01f) < 0.35f, "Sine crest factor should be ~3.01 dB");

        if (idx == 0)
            refLufs = m.integratedLufs;
        else
            ok &= expect(std::abs(m.integratedLufs - refLufs) < 0.35f, "Integrated LUFS must be consistent across sample rates");
    }
    return ok;
}


bool testLufsWindowValidity()
{
    bool ok = true;
    constexpr double sr = 48000.0;
    const float amp = std::pow(10.0f, -18.0f / 20.0f);

    ChannelDspAnalyzer shortRun;
    shortRun.prepare(sr);
    feedSine(shortRun, sr, 1000.0f, amp, amp, 2.9);
    const auto shortMetrics = shortRun.getMetrics();
    ok &= expect(!shortMetrics.shortTermValid, "Short-Term LUFS must remain invalid before a complete 3-second window");
    ok &= expect(shortMetrics.shortTermLufs <= -69.9f, "Incomplete Short-Term LUFS must not expose a partial value");
    ok &= expect(shortMetrics.integratedValid, "Integrated LUFS may become valid after a complete 400 ms block");

    ChannelDspAnalyzer completeRun;
    completeRun.prepare(sr);
    feedSine(completeRun, sr, 1000.0f, amp, amp, 3.1);
    const auto completeMetrics = completeRun.getMetrics();
    ok &= expect(completeMetrics.shortTermValid, "Short-Term LUFS must become valid after 3 seconds");
    ok &= expect(completeMetrics.integratedValid, "Integrated LUFS should be valid after valid gated blocks");
    return ok;
}

bool testMonoAndDualMonoLufsWeighting()
{
    bool ok = true;
    constexpr double sr = 48000.0;
    const float amp = std::pow(10.0f, -14.0f / 20.0f);

    ChannelDspAnalyzer dualMono;
    dualMono.prepare(sr);
    feedSine(dualMono, sr, 1000.0f, amp, amp, 3.5);
    const auto stereoMetrics = dualMono.getMetrics();

    ChannelDspAnalyzer mono;
    mono.prepare(sr);
    feedMonoSine(mono, sr, 1000.0f, amp, 3.5);
    const auto monoMetrics = mono.getMetrics();

    ok &= expect(std::abs((stereoMetrics.integratedLufs - monoMetrics.integratedLufs) - 3.01f) < 0.35f,
                 "Dual-mono LUFS should be approximately 3.01 LU above a single-channel mono signal");
    ok &= expect(std::abs(stereoMetrics.integratedLufs - (-14.04f)) < 0.45f,
                 "1 kHz dual-mono at -14 dBFS peak should calibrate near -14.04 LUFS");
    ok &= expect(std::abs(monoMetrics.integratedLufs - (-17.05f)) < 0.45f,
                 "1 kHz mono at -14 dBFS peak should calibrate near -17.05 LUFS");
    return ok;
}

bool testSilenceGating()
{
    bool ok = true;
    constexpr double sr = 48000.0;
    const float amp = std::pow(10.0f, -14.0f / 20.0f);

    ChannelDspAnalyzer continuous;
    continuous.prepare(sr);
    feedSine(continuous, sr, 1000.0f, amp, amp, 2.0);
    const float refLufs = continuous.getMetrics().integratedLufs;

    ChannelDspAnalyzer gated;
    gated.prepare(sr);
    feedSine(gated, sr, 1000.0f, amp, amp, 2.0);
    feedSilence(gated, sr, 4.0);
    const auto gm = gated.getMetrics();

    ok &= expect(std::abs(gm.integratedLufs - refLufs) < 0.5f, "Long silence must not drag down Integrated LUFS");
    ok &= expect(gm.temporalDensity > 0.28f && gm.temporalDensity < 0.38f, "Temporal density should reflect ~33% activity");
    return ok;
}

bool testSpectralBands()
{
    bool ok = true;
    constexpr double sr = 48000.0;
    const float amp = 0.25f;

    auto dominantBandForFreq = [&](float freqHz) -> int
    {
        ChannelDspAnalyzer analyzer;
        analyzer.prepare(sr);
        feedSine(analyzer, sr, freqHz, amp, amp, 1.0);
        const auto dist = analyzer.getMetrics().bandDistribution;
        return static_cast<int>(std::distance(dist.begin(), std::max_element(dist.begin(), dist.end())));
    };

    ok &= expect(dominantBandForFreq(40.0f) == static_cast<int>(SpectralBand::Sub), "40 Hz should dominate Sub band");
    ok &= expect(dominantBandForFreq(1000.0f) == static_cast<int>(SpectralBand::Mid), "1 kHz should dominate Mid band");
    ok &= expect(dominantBandForFreq(10000.0f) == static_cast<int>(SpectralBand::High), "10 kHz should dominate High band");
    return ok;
}

bool testStereoAndPhase()
{
    bool ok = true;
    constexpr double sr = 48000.0;
    const float amp = 0.25f;

    ChannelDspAnalyzer monoLike;
    monoLike.prepare(sr);
    feedSine(monoLike, sr, 500.0f, amp, amp, 1.0);
    const auto mm = monoLike.getMetrics();
    ok &= expect(mm.stereoCorrelation > 0.99f, "L=R correlation should be +1.0");
    ok &= expect(mm.stereoWidth < 0.01f, "L=R stereo width should be 0.0");
    ok &= expect(std::abs(mm.monoCompatibilityDb) < 0.1f, "L=R mono compatibility should be 0 dB");

    ChannelDspAnalyzer outOfPhase;
    outOfPhase.prepare(sr);
    feedSine(outOfPhase, sr, 500.0f, amp, -amp, 1.0);
    const auto om = outOfPhase.getMetrics();
    ok &= expect(om.stereoCorrelation < -0.99f, "L=-R correlation should be -1.0");
    ok &= expect(om.stereoWidth > 0.99f, "L=-R stereo width should be 1.0");
    ok &= expect(om.monoCompatibilityDb < -20.0f, "L=-R should flag severe mono cancellation");
    for (size_t band = 0; band < mm.bandDistribution.size(); ++band)
        ok &= expect(std::abs(mm.bandDistribution[band] - om.bandDistribution[band]) < 1.0e-4f,
                     "Spectral distribution must be phase-invariant for equal-energy L/R signals");
    return ok;
}
} // namespace

int main()
{
    bool ok = true;
    ok &= testSampleRateConsistencyAndLufs();
    ok &= testSilenceGating();
    ok &= testLufsWindowValidity();
    ok &= testMonoAndDualMonoLufsWeighting();
    ok &= testSpectralBands();
    ok &= testStereoAndPhase();

    if (!ok)
        return 1;

    std::cout << "[PASS] All CRAY LDR MIX BLUEPRINT Phase 2 DspAnalyzerTests passed.\n";
    return 0;
}
