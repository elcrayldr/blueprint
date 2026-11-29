#include "DSP/KWeightingFilter.h"
#include <cmath>

namespace cray::blueprint::dsp
{

namespace
{
constexpr double kPi = 3.14159265358979323846;
}

void KWeightingFilter::prepare(double sampleRate) noexcept
{
    const double fs = (sampleRate > 1000.0) ? sampleRate : 48000.0;

    // Stage 1: ITU-R BS.1770-4 acoustic head-modeling high-shelf (+3.99984385 dB)
    {
        constexpr double db = 3.999843853973347;
        constexpr double f0 = 1681.974450955533;
        constexpr double Q  = 0.7071752369554196;

        const double K  = std::tan(kPi * f0 / fs);
        const double Vh = std::pow(10.0, db / 20.0);
        const double Vb = std::pow(Vh, 0.4996667741545416);

        const double a0 = 1.0 + K / Q + K * K;
        const double b0 = (Vh + Vb * K / Q + K * K) / a0;
        const double b1 = 2.0 * (K * K - Vh) / a0;
        const double b2 = (Vh - Vb * K / Q + K * K) / a0;
        const double a1 = 2.0 * (K * K - 1.0) / a0;
        const double a2 = (1.0 - K / Q + K * K) / a0;

        for (auto& f : stage1)
        {
            f.b0 = b0;
            f.b1 = b1;
            f.b2 = b2;
            f.a1 = a1;
            f.a2 = a2;
        }
    }

    // Stage 2: RLB high-pass weighting (~38.135 Hz)
    {
        constexpr double f0 = 38.13547087602444;
        constexpr double Q  = 0.5003270373238773;

        const double K  = std::tan(kPi * f0 / fs);
        const double a0 = 1.0 + K / Q + K * K;
        const double b0 = 1.0 / a0;
        const double b1 = -2.0 / a0;
        const double b2 = 1.0 / a0;
        const double a1 = 2.0 * (K * K - 1.0) / a0;
        const double a2 = (1.0 - K / Q + K * K) / a0;

        for (auto& f : stage2)
        {
            f.b0 = b0;
            f.b1 = b1;
            f.b2 = b2;
            f.a1 = a1;
            f.a2 = a2;
        }
    }

    reset();
}

void KWeightingFilter::reset() noexcept
{
    for (auto& f : stage1)
        f.reset();
    for (auto& f : stage2)
        f.reset();
}

float KWeightingFilter::processSample(int channel, float x) noexcept
{
    if (channel < 0 || channel >= kMaxChannels)
        return x;

    const double s1 = stage1[static_cast<size_t>(channel)].process(static_cast<double>(x));
    const double s2 = stage2[static_cast<size_t>(channel)].process(s1);
    return static_cast<float>(s2);
}

} // namespace cray::blueprint::dsp
