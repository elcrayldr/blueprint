#pragma once

#include "DSP/KWeightingFilter.h"
#include "DSP/SpectralBandAnalyzer.h"
#include "DSP/TruePeakDetector.h"

#include <array>
#include <cstdint>

namespace cray::blueprint::dsp
{

struct ChannelMetrics
{
    // Level & Dynamics
    float rmsDb = -100.0f;
    float activeRmsDb = -100.0f;
    float peakDb = -100.0f;
    float truePeakDb = -100.0f;
    float shortTermLufs = -70.0f;
    float integratedLufs = -70.0f;
    float crestFactorDb = 0.0f;
    float dynamicRangeDb = 0.0f;
    bool clipping = false;
    bool shortTermValid = false;
    bool integratedValid = false;

    // Spectral (Sub, Bass, LowMid, Mid, HighMid, High)
    std::array<float, SpectralBandAnalyzer::kNumBands> bandEnergyDb {};
    std::array<float, SpectralBandAnalyzer::kNumBands> bandDistribution {};

    // Temporal
    bool isActive = false;
    double activeDurationSec = 0.0;
    double totalDurationSec = 0.0;
    float temporalDensity = 0.0f;
    float transientDensityPerSec = 0.0f;
    float phraseVariationDb = 0.0f;
    float signalStability = 1.0f;

    // Stereo
    float stereoCorrelation = 1.0f;
    float stereoWidth = 0.0f;
    float monoCompatibilityDb = 0.0f;
    float midRmsDb = -100.0f;
    float sideRmsDb = -100.0f;
    float midSideDiffDb = 0.0f;
};

/**
 * Real-time, zero-allocation per-feed DSP analyzer.
 * Computes K-weighted Short-Term & Integrated LUFS with BS.1770-style gating,
 * an estimated 4x inter-sample peak, Crest Factor, Dynamic Range, 6-band Spectral Energy,
 * Temporal Activity/Transients/Phrase Stability, and Stereo M/S Correlation.
 */
class ChannelDspAnalyzer
{
public:
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    void processBlock(const float* left, const float* right, int numSamples) noexcept;

    ChannelMetrics getMetrics() const noexcept;

private:
    void finalize100msBlock() noexcept;
    float computeIntegratedLufs() const noexcept;
    float computeDynamicRangeDb() const noexcept;
    float computePhraseVariationDb() const noexcept;

    double fs = 48000.0;
    int samplesPer100ms = 4800;
    int current100msCount = 0;

    KWeightingFilter kWeighting;
    TruePeakDetector truePeakDetector;
    SpectralBandAnalyzer spectralAnalyzer;

    // 100 ms accumulators for K-weighted LUFS (L and R)
    double kwSumSq100msL = 0.0;
    double kwSumSq100msR = 0.0;

    // 30 x 100ms = 3.0s Short-Term LUFS ring buffer
    static constexpr int kShortTermSlots = 30;
    std::array<double, kShortTermSlots> stRingL {};
    std::array<double, kShortTermSlots> stRingR {};
    int stRingPos = 0;
    int stRingFilled = 0;

    // 4 x 100ms = 400ms Gating block ring buffer for Integrated LUFS
    static constexpr int kGateSlots = 4;
    std::array<double, kGateSlots> gateRingL {};
    std::array<double, kGateSlots> gateRingR {};
    int gateRingPos = 0;
    int gateRingFilled = 0;

    // Fixed histogram for Integrated LUFS & LRA: [-70.0, +10.0] LUFS in 0.1 LU bins
    static constexpr int kHistBins = 800;
    static constexpr float kHistMinLufs = -70.0f;
    static constexpr float kHistStep = 0.1f;
    std::array<uint32_t, kHistBins> integratedHist {};
    std::array<uint32_t, kHistBins> shortTermHist {};
    uint32_t integratedBlockCount = 0;
    uint32_t shortTermBlockCount = 0;

    // Overall level & dynamics accumulators
    float lastBlockRmsDb = -100.0f;
    float maxPeakLinear = 0.0f;
    float maxTruePeakLinear = 0.0f;
    double activeSumSq = 0.0;
    double activeSampleCount = 0.0;
    double totalSamplesProcessed = 0.0;
    bool currentBlockActive = false;

    // Transient detection
    float fastEnv = 0.0f;
    float slowEnv = 0.0f;
    float fastCoeff = 0.0f;
    float slowCoeff = 0.0f;
    int transientHoldoffSamples = 0;
    int transientHoldoffCounter = 0;
    uint32_t transientCount = 0;

    // Stereo accumulators (active samples only)
    double sumLL = 0.0;
    double sumRR = 0.0;
    double sumLR = 0.0;
    double sumMidSq = 0.0;
    double sumSideSq = 0.0;
    double stereoSampleCount = 0.0;
    bool isStereoFeed = false;

    float latestShortTermLufs = -70.0f;
};

} // namespace cray::blueprint::dsp
