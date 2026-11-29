#pragma once

#include <array>

namespace cray::blueprint::dsp
{

enum class SpectralBand : int
{
    Sub = 0,     // 20 - 60 Hz
    Bass,        // 60 - 150 Hz
    LowMid,      // 150 - 500 Hz
    Mid,         // 500 - 2000 Hz
    HighMid,     // 2000 - 6000 Hz
    High,        // 6000 - 20000 Hz
    Count
};

/**
 * 6-band Butterworth bandpass energy analyzer.
 * Processes left/right independently and combines channel energy, avoiding phase cancellation.
 * Zero heap allocations in audio thread.
 */
class SpectralBandAnalyzer
{
public:
    static constexpr int kNumBands = static_cast<int>(SpectralBand::Count);

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    void processMonoSample(float x) noexcept;
    void processStereoSample(float left, float right) noexcept;

    // Returns mean-square energy accumulated since last reset or snapshot, or instantaneous dB
    std::array<float, kNumBands> getBandEnergyDb() const noexcept;
    std::array<float, kNumBands> getBandNormalizedDistribution() const noexcept;

private:
    struct BandpassBiquad
    {
        double b0 = 0.0, b1 = 0.0, b2 = 0.0;
        double a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;

        void configureBandpass(double sampleRate, double lowHz, double highHz) noexcept;
        void reset() noexcept { z1 = 0.0; z2 = 0.0; }
        double process(double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    std::array<std::array<BandpassBiquad, kNumBands>, 2> filters;
    std::array<double, kNumBands> bandSumSquares {};
    double sampleCount = 0.0;
};

} // namespace cray::blueprint::dsp
