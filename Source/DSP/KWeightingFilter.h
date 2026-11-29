#pragma once

#include <array>

namespace cray::blueprint::dsp
{

/**
 * ITU-R BS.1770-4 K-Weighting filter (Stage 1 high-shelf + Stage 2 RLB high-pass).
 * Computes exact bilinear-transform biquad coefficients for any sample rate
 * (44.1, 48, 88.2, 96 kHz, etc.) with zero heap allocations.
 */
class KWeightingFilter
{
public:
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    float processSample(int channel, float x) noexcept;

private:
    struct Biquad
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0;
        double a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;

        void reset() noexcept
        {
            z1 = 0.0;
            z2 = 0.0;
        }

        double process(double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    static constexpr int kMaxChannels = 2;
    std::array<Biquad, kMaxChannels> stage1; // Pre-filter high-shelf
    std::array<Biquad, kMaxChannels> stage2; // RLB high-pass
};

} // namespace cray::blueprint::dsp
