#pragma once

#include <array>
#include <cmath>

namespace cray::blueprint::dsp
{

/**
 * Low-cost 4x inter-sample peak estimator using 4-point cubic interpolation.
 * This is an estimate, not a standards-certified ITU-R BS.1770 true-peak meter.
 * Zero heap allocations and minimal CPU overhead across 16 buses.
 */
class TruePeakDetector
{
public:
    void reset() noexcept
    {
        for (auto& h : history)
            h.fill(0.0f);
    }

    float processSample(int channel, float x) noexcept
    {
        if (channel < 0 || channel >= kMaxChannels)
            return std::abs(x);

        auto& h = history[static_cast<size_t>(channel)];
        h[0] = h[1];
        h[1] = h[2];
        h[2] = h[3];
        h[3] = x;

        const float y0 = h[0];
        const float y1 = h[1];
        const float y2 = h[2];
        const float y3 = h[3];

        float maxPeak = std::abs(y1);

        // Evaluate 3 fractional phases (0.25, 0.50, 0.75) between y1 and y2
        constexpr std::array<float, 3> phases { 0.25f, 0.50f, 0.75f };
        for (float t : phases)
        {
            const float c0 = y1;
            const float c1 = 0.5f * (y2 - y0);
            const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
            const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
            const float interp = ((c3 * t + c2) * t + c1) * t + c0;
            const float absInterp = std::abs(interp);
            if (absInterp > maxPeak)
                maxPeak = absInterp;
        }

        return maxPeak;
    }

private:
    static constexpr int kMaxChannels = 2;
    std::array<std::array<float, 4>, kMaxChannels> history {};
};

} // namespace cray::blueprint::dsp
