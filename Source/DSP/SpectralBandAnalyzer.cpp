#include "DSP/SpectralBandAnalyzer.h"
#include <algorithm>
#include <cmath>

namespace cray::blueprint::dsp
{

namespace
{
constexpr double kPi = 3.14159265358979323846;
constexpr float kSilenceDb = -100.0f;

struct BandEdge { double lowHz; double highHz; };
constexpr std::array<BandEdge, SpectralBandAnalyzer::kNumBands> kBandEdges = {{
    {   20.0,    60.0 },
    {   60.0,   150.0 },
    {  150.0,   500.0 },
    {  500.0,  2000.0 },
    { 2000.0,  6000.0 },
    { 6000.0, 20000.0 }
}};
} // namespace

void SpectralBandAnalyzer::BandpassBiquad::configureBandpass(double sampleRate, double lowHz, double highHz) noexcept
{
    const double fs = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    const double nyquist = 0.48 * fs;
    const double fLow = std::max(10.0, std::min(lowHz, nyquist * 0.8));
    const double fHigh = std::max(fLow * 1.2, std::min(highHz, nyquist));

    const double centerHz = std::sqrt(fLow * fHigh);
    const double bandwidthHz = std::max(10.0, fHigh - fLow);
    const double Q = std::max(0.35, centerHz / bandwidthHz);

    const double w0 = 2.0 * kPi * centerHz / fs;
    const double alpha = std::sin(w0) / (2.0 * Q);
    const double cosW0 = std::cos(w0);

    const double a0 = 1.0 + alpha;
    b0 = alpha / a0;
    b1 = 0.0;
    b2 = -alpha / a0;
    a1 = (-2.0 * cosW0) / a0;
    a2 = (1.0 - alpha) / a0;
}

void SpectralBandAnalyzer::prepare(double sampleRate) noexcept
{
    for (auto& channelFilters : filters)
        for (int i = 0; i < kNumBands; ++i)
            channelFilters[static_cast<size_t>(i)].configureBandpass(
                sampleRate,
                kBandEdges[static_cast<size_t>(i)].lowHz,
                kBandEdges[static_cast<size_t>(i)].highHz);

    reset();
}

void SpectralBandAnalyzer::reset() noexcept
{
    for (auto& channelFilters : filters)
        for (auto& f : channelFilters)
            f.reset();
    bandSumSquares.fill(0.0);
    sampleCount = 0.0;
}

void SpectralBandAnalyzer::processMonoSample(float x) noexcept
{
    processStereoSample(x, x);
}

void SpectralBandAnalyzer::processStereoSample(float left, float right) noexcept
{
    const std::array<double, 2> input { static_cast<double>(left), static_cast<double>(right) };
    for (int ch = 0; ch < 2; ++ch)
    {
        for (int i = 0; i < kNumBands; ++i)
        {
            const double y = filters[static_cast<size_t>(ch)][static_cast<size_t>(i)].process(input[static_cast<size_t>(ch)]);
            bandSumSquares[static_cast<size_t>(i)] += y * y;
        }
    }
    sampleCount += 2.0;
}

std::array<float, SpectralBandAnalyzer::kNumBands> SpectralBandAnalyzer::getBandEnergyDb() const noexcept
{
    std::array<float, kNumBands> result {};
    if (sampleCount <= 0.0)
    {
        result.fill(kSilenceDb);
        return result;
    }

    for (int i = 0; i < kNumBands; ++i)
    {
        const double meanSq = bandSumSquares[static_cast<size_t>(i)] / sampleCount;
        if (meanSq <= 1.0e-10)
            result[static_cast<size_t>(i)] = kSilenceDb;
        else
            result[static_cast<size_t>(i)] = std::max(kSilenceDb, static_cast<float>(10.0 * std::log10(meanSq)));
    }
    return result;
}

std::array<float, SpectralBandAnalyzer::kNumBands> SpectralBandAnalyzer::getBandNormalizedDistribution() const noexcept
{
    std::array<float, kNumBands> dist {};
    double total = 0.0;
    for (double s : bandSumSquares)
        total += s;

    if (total <= 1.0e-12)
        return dist;

    for (int i = 0; i < kNumBands; ++i)
        dist[static_cast<size_t>(i)] = static_cast<float>(bandSumSquares[static_cast<size_t>(i)] / total);

    return dist;
}

} // namespace cray::blueprint::dsp
