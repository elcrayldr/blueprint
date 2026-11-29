#include "DSP/ChannelDspAnalyzer.h"
#include <algorithm>
#include <cmath>

namespace cray::blueprint::dsp
{

namespace
{
constexpr float kSilenceDb = -100.0f;
constexpr float kMinLufs = -70.0f;
constexpr float kActivityThresholdLinear = 0.001778279f; // -55 dBFS
constexpr float kClipThresholdLinear = 0.999f;

float linearToDb(float linear, float floorDb = kSilenceDb) noexcept
{
    if (linear <= 1.0e-5f)
        return floorDb;
    return std::max(floorDb, 20.0f * std::log10(linear));
}

float meanSqToDb(double meanSq, float floorDb = kSilenceDb) noexcept
{
    if (meanSq <= 1.0e-10)
        return floorDb;
    return std::max(floorDb, static_cast<float>(10.0 * std::log10(meanSq)));
}

int lufsToHistBin(float lufs, int numBins, float minLufs, float step) noexcept
{
    const int bin = static_cast<int>((lufs - minLufs) / step);
    return std::max(0, std::min(numBins - 1, bin));
}
} // namespace

void ChannelDspAnalyzer::prepare(double sampleRate) noexcept
{
    fs = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    samplesPer100ms = std::max(64, static_cast<int>(std::round(fs * 0.1)));

    kWeighting.prepare(fs);
    spectralAnalyzer.prepare(fs);

    // Envelope coefficients for transient detection (1 ms attack/release fast, 50 ms slow)
    fastCoeff = static_cast<float>(std::exp(-1.0 / (0.001 * fs)));
    slowCoeff = static_cast<float>(std::exp(-1.0 / (0.050 * fs)));
    transientHoldoffSamples = static_cast<int>(0.040 * fs); // 40 ms holdoff

    reset();
}

void ChannelDspAnalyzer::reset() noexcept
{
    kWeighting.reset();
    truePeakDetector.reset();
    spectralAnalyzer.reset();

    current100msCount = 0;
    kwSumSq100msL = 0.0;
    kwSumSq100msR = 0.0;

    stRingL.fill(0.0);
    stRingR.fill(0.0);
    stRingPos = 0;
    stRingFilled = 0;

    gateRingL.fill(0.0);
    gateRingR.fill(0.0);
    gateRingPos = 0;
    gateRingFilled = 0;

    integratedHist.fill(0);
    shortTermHist.fill(0);
    integratedBlockCount = 0;
    shortTermBlockCount = 0;

    lastBlockRmsDb = kSilenceDb;
    maxPeakLinear = 0.0f;
    maxTruePeakLinear = 0.0f;
    activeSumSq = 0.0;
    activeSampleCount = 0.0;
    totalSamplesProcessed = 0.0;
    currentBlockActive = false;

    fastEnv = 0.0f;
    slowEnv = 0.0f;
    transientHoldoffCounter = 0;
    transientCount = 0;

    sumLL = 0.0;
    sumRR = 0.0;
    sumLR = 0.0;
    sumMidSq = 0.0;
    sumSideSq = 0.0;
    stereoSampleCount = 0.0;
    isStereoFeed = false;

    latestShortTermLufs = kMinLufs;
}

void ChannelDspAnalyzer::processBlock(const float* left, const float* right, int numSamples) noexcept
{
    if (left == nullptr || numSamples <= 0)
        return;

    const bool hasRight = (right != nullptr);
    isStereoFeed = hasRight;

    double blockSumSq = 0.0;
    float blockPeak = 0.0f;

    // First pass: check block RMS for activity gating
    for (int i = 0; i < numSamples; ++i)
    {
        const float l = left[i];
        const float r = hasRight ? right[i] : l;
        blockPeak = std::max(blockPeak, std::max(std::abs(l), std::abs(r)));
        blockSumSq += 0.5 * (static_cast<double>(l) * l + static_cast<double>(r) * r);
    }

    const double blockMeanSq = blockSumSq / static_cast<double>(numSamples);
    const float blockRmsLinear = static_cast<float>(std::sqrt(blockMeanSq));
    lastBlockRmsDb = linearToDb(blockRmsLinear);
    maxPeakLinear = std::max(maxPeakLinear, blockPeak);

    currentBlockActive = (blockRmsLinear >= kActivityThresholdLinear);
    totalSamplesProcessed += static_cast<double>(numSamples);

    if (currentBlockActive)
    {
        activeSumSq += blockSumSq;
        activeSampleCount += static_cast<double>(numSamples);
    }

    for (int i = 0; i < numSamples; ++i)
    {
        const float l = left[i];
        const float r = hasRight ? right[i] : l;

        // True Peak (4x oversampled)
        const float tpL = truePeakDetector.processSample(0, l);
        maxTruePeakLinear = std::max(maxTruePeakLinear, tpL);
        if (hasRight)
        {
            const float tpR = truePeakDetector.processSample(1, r);
            maxTruePeakLinear = std::max(maxTruePeakLinear, tpR);
        }

        // K-Weighting for LUFS
        const float kwL = kWeighting.processSample(0, l);
        const float kwR = hasRight ? kWeighting.processSample(1, r) : 0.0f;
        kwSumSq100msL += static_cast<double>(kwL) * kwL;
        kwSumSq100msR += static_cast<double>(kwR) * kwR;

        // Mono sum for spectral & transient analysis
        const float mono = 0.5f * (std::abs(l) + std::abs(r));
        if (currentBlockActive)
        {
            spectralAnalyzer.processStereoSample(l, r);

            const float absMono = std::abs(mono);
            fastEnv = fastCoeff * fastEnv + (1.0f - fastCoeff) * absMono;
            slowEnv = slowCoeff * slowEnv + (1.0f - slowCoeff) * absMono;

            if (transientHoldoffCounter > 0)
            {
                --transientHoldoffCounter;
            }
            else if (fastEnv > slowEnv * 2.5f && fastEnv > kActivityThresholdLinear * 2.0f)
            {
                ++transientCount;
                transientHoldoffCounter = transientHoldoffSamples;
            }

            if (hasRight)
            {
                const double dl = static_cast<double>(l);
                const double dr = static_cast<double>(r);
                const double mid = 0.5 * (dl + dr);
                const double side = 0.5 * (dl - dr);
                sumLL += dl * dl;
                sumRR += dr * dr;
                sumLR += dl * dr;
                sumMidSq += mid * mid;
                sumSideSq += side * side;
                stereoSampleCount += 1.0;
            }
        }

        if (++current100msCount >= samplesPer100ms)
            finalize100msBlock();
    }
}

void ChannelDspAnalyzer::finalize100msBlock() noexcept
{
    const double meanL = kwSumSq100msL / static_cast<double>(current100msCount);
    const double meanR = kwSumSq100msR / static_cast<double>(current100msCount);
    kwSumSq100msL = 0.0;
    kwSumSq100msR = 0.0;
    current100msCount = 0;

    // Update 3.0s Short-Term LUFS ring
    stRingL[static_cast<size_t>(stRingPos)] = meanL;
    stRingR[static_cast<size_t>(stRingPos)] = meanR;
    stRingPos = (stRingPos + 1) % kShortTermSlots;
    stRingFilled = std::min(kShortTermSlots, stRingFilled + 1);

    double stSumL = 0.0;
    double stSumR = 0.0;
    for (int i = 0; i < stRingFilled; ++i)
    {
        stSumL += stRingL[static_cast<size_t>(i)];
        stSumR += stRingR[static_cast<size_t>(i)];
    }
    const double stEnergy = (stSumL + stSumR) / static_cast<double>(stRingFilled);
    if (stEnergy > 1.0e-10)
    {
        latestShortTermLufs = std::max(kMinLufs, static_cast<float>(-0.691 + 10.0 * std::log10(stEnergy)));
        if (stRingFilled == kShortTermSlots && latestShortTermLufs > kMinLufs + 0.1f)
        {
            const int bin = lufsToHistBin(latestShortTermLufs, kHistBins, kHistMinLufs, kHistStep);
            ++shortTermHist[static_cast<size_t>(bin)];
            ++shortTermBlockCount;
        }
    }
    else
    {
        latestShortTermLufs = kMinLufs;
    }

    // Update 400ms Gating ring for Integrated LUFS
    gateRingL[static_cast<size_t>(gateRingPos)] = meanL;
    gateRingR[static_cast<size_t>(gateRingPos)] = meanR;
    gateRingPos = (gateRingPos + 1) % kGateSlots;
    gateRingFilled = std::min(kGateSlots, gateRingFilled + 1);

    if (gateRingFilled == kGateSlots)
    {
        double gSumL = 0.0;
        double gSumR = 0.0;
        for (int i = 0; i < kGateSlots; ++i)
        {
            gSumL += gateRingL[static_cast<size_t>(i)];
            gSumR += gateRingR[static_cast<size_t>(i)];
        }
        const double gEnergy = (gSumL + gSumR) / static_cast<double>(kGateSlots);
        if (gEnergy > 1.0e-10)
        {
            const float blockLufs = static_cast<float>(-0.691 + 10.0 * std::log10(gEnergy));
            if (blockLufs > kMinLufs)
            {
                const int bin = lufsToHistBin(blockLufs, kHistBins, kHistMinLufs, kHistStep);
                ++integratedHist[static_cast<size_t>(bin)];
                ++integratedBlockCount;
            }
        }
    }
}

float ChannelDspAnalyzer::computeIntegratedLufs() const noexcept
{
    if (integratedBlockCount == 0)
        return kMinLufs;

    // Pass 1: Ungated mean energy above -70 LUFS
    double ungatedEnergySum = 0.0;
    double binEnergy = std::pow(10.0, (static_cast<double>(kHistMinLufs) + 0.5 * kHistStep + 0.691) / 10.0);
    const double binEnergyRatio = std::pow(10.0, static_cast<double>(kHistStep) / 10.0);
    for (int b = 0; b < kHistBins; ++b)
    {
        const uint32_t count = integratedHist[static_cast<size_t>(b)];
        if (count != 0)
            ungatedEnergySum += static_cast<double>(count) * binEnergy;
        binEnergy *= binEnergyRatio;
    }

    const double ungatedMean = ungatedEnergySum / static_cast<double>(integratedBlockCount);
    if (ungatedMean <= 1.0e-10)
        return kMinLufs;

    const double relativeThreshold = -0.691 + 10.0 * std::log10(ungatedMean) - 10.0;

    // Pass 2: Gated mean energy above relativeThreshold
    double gatedEnergySum = 0.0;
    uint32_t gatedCount = 0;
    binEnergy = std::pow(10.0, (static_cast<double>(kHistMinLufs) + 0.5 * kHistStep + 0.691) / 10.0);
    for (int b = 0; b < kHistBins; ++b)
    {
        const uint32_t count = integratedHist[static_cast<size_t>(b)];
        const double binLufs = static_cast<double>(kHistMinLufs) + (static_cast<double>(b) + 0.5) * kHistStep;
        if (count != 0 && binLufs >= relativeThreshold)
        {
            gatedEnergySum += static_cast<double>(count) * binEnergy;
            gatedCount += count;
        }
        binEnergy *= binEnergyRatio;
    }

    if (gatedCount == 0)
        return kMinLufs;

    const double gatedMean = gatedEnergySum / static_cast<double>(gatedCount);
    return std::max(kMinLufs, static_cast<float>(-0.691 + 10.0 * std::log10(gatedMean)));
}

float ChannelDspAnalyzer::computeDynamicRangeDb() const noexcept
{
    if (shortTermBlockCount < 5)
        return 0.0f;

    const uint32_t p10Target = static_cast<uint32_t>(std::floor(0.10 * shortTermBlockCount));
    const uint32_t p95Target = static_cast<uint32_t>(std::floor(0.95 * shortTermBlockCount));

    uint32_t cumulative = 0;
    float p10Lufs = kMinLufs;
    float p95Lufs = kMinLufs;
    bool foundP10 = false;

    for (int b = 0; b < kHistBins; ++b)
    {
        const uint32_t count = shortTermHist[static_cast<size_t>(b)];
        if (count == 0)
            continue;

        cumulative += count;
        const float binLufs = kHistMinLufs + (static_cast<float>(b) + 0.5f) * kHistStep;
        if (!foundP10 && cumulative >= p10Target)
        {
            p10Lufs = binLufs;
            foundP10 = true;
        }
        if (cumulative >= p95Target)
        {
            p95Lufs = binLufs;
            break;
        }
    }

    return std::max(0.0f, p95Lufs - p10Lufs);
}

float ChannelDspAnalyzer::computePhraseVariationDb() const noexcept
{
    if (shortTermBlockCount < 2)
        return 0.0f;

    double sum = 0.0;
    for (int b = 0; b < kHistBins; ++b)
    {
        const uint32_t count = shortTermHist[static_cast<size_t>(b)];
        if (count == 0)
            continue;
        const double binLufs = static_cast<double>(kHistMinLufs) + (static_cast<double>(b) + 0.5) * kHistStep;
        sum += static_cast<double>(count) * binLufs;
    }

    const double mean = sum / static_cast<double>(shortTermBlockCount);
    double varSum = 0.0;
    for (int b = 0; b < kHistBins; ++b)
    {
        const uint32_t count = shortTermHist[static_cast<size_t>(b)];
        if (count == 0)
            continue;
        const double binLufs = static_cast<double>(kHistMinLufs) + (static_cast<double>(b) + 0.5) * kHistStep;
        const double diff = binLufs - mean;
        varSum += static_cast<double>(count) * diff * diff;
    }

    return static_cast<float>(std::sqrt(varSum / static_cast<double>(shortTermBlockCount)));
}

ChannelMetrics ChannelDspAnalyzer::getMetrics() const noexcept
{
    ChannelMetrics m;

    m.rmsDb = lastBlockRmsDb;
    m.activeRmsDb = (activeSampleCount > 0.0) ? meanSqToDb(activeSumSq / activeSampleCount) : kSilenceDb;
    m.peakDb = linearToDb(maxPeakLinear);
    m.truePeakDb = linearToDb(maxTruePeakLinear);
    m.shortTermValid = (stRingFilled == kShortTermSlots);
    m.integratedValid = (integratedBlockCount > 0);
    m.shortTermLufs = m.shortTermValid ? latestShortTermLufs : kMinLufs;
    m.integratedLufs = m.integratedValid ? computeIntegratedLufs() : kMinLufs;
    m.crestFactorDb = (activeSampleCount > 0.0) ? std::max(0.0f, m.truePeakDb - m.activeRmsDb) : 0.0f;
    m.dynamicRangeDb = computeDynamicRangeDb();
    m.clipping = (maxTruePeakLinear >= kClipThresholdLinear) || (maxPeakLinear >= kClipThresholdLinear);

    m.bandEnergyDb = spectralAnalyzer.getBandEnergyDb();
    m.bandDistribution = spectralAnalyzer.getBandNormalizedDistribution();

    m.isActive = currentBlockActive;
    m.activeDurationSec = activeSampleCount / fs;
    m.totalDurationSec = totalSamplesProcessed / fs;
    m.temporalDensity = (m.totalDurationSec > 0.001)
        ? static_cast<float>(std::min(1.0, m.activeDurationSec / m.totalDurationSec))
        : 0.0f;
    m.transientDensityPerSec = (m.activeDurationSec > 0.05)
        ? static_cast<float>(static_cast<double>(transientCount) / m.activeDurationSec)
        : 0.0f;
    m.phraseVariationDb = computePhraseVariationDb();
    m.signalStability = 1.0f / (1.0f + m.phraseVariationDb / 6.0f);

    if (isStereoFeed && stereoSampleCount > 0.0)
    {
        const double denom = std::sqrt(sumLL * sumRR);
        m.stereoCorrelation = (denom > 1.0e-12) ? static_cast<float>(std::max(-1.0, std::min(1.0, sumLR / denom))) : 1.0f;

        const double rmsMid = std::sqrt(sumMidSq / stereoSampleCount);
        const double rmsSide = std::sqrt(sumSideSq / stereoSampleCount);
        m.stereoWidth = (rmsMid + rmsSide > 1.0e-9) ? static_cast<float>(rmsSide / (rmsMid + rmsSide)) : 0.0f;

        const double stereoEnergy = 0.5 * (sumLL + sumRR);
        m.monoCompatibilityDb = (stereoEnergy > 1.0e-12)
            ? std::max(-30.0f, static_cast<float>(10.0 * std::log10(std::max(1.0e-12, sumMidSq) / stereoEnergy)))
            : 0.0f;

        m.midRmsDb = linearToDb(static_cast<float>(rmsMid));
        m.sideRmsDb = linearToDb(static_cast<float>(rmsSide));
        m.midSideDiffDb = m.midRmsDb - m.sideRmsDb;
    }
    else
    {
        m.stereoCorrelation = 1.0f;
        m.stereoWidth = 0.0f;
        m.monoCompatibilityDb = 0.0f;
        m.midRmsDb = m.activeRmsDb;
        m.sideRmsDb = kSilenceDb;
        m.midSideDiffDb = m.activeRmsDb - kSilenceDb;
    }

    return m;
}

} // namespace cray::blueprint::dsp
