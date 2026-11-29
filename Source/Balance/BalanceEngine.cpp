#include "Balance/BalanceEngine.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace cray::blueprint::balance
{

namespace
{
bool isVocalRole(MusicalRole role) noexcept
{
    return getMusicalRoleInfo(role).category == RoleCategory::Vocals;
}

float getEffectiveLufs(const dsp::ChannelMetrics& m) noexcept
{
    // Live balance must follow the current 3-second window once it is valid.
    // Integrated loudness is only a fallback during the initial analysis window.
    if (m.shortTermValid)
        return m.shortTermLufs;
    if (m.integratedValid)
        return m.integratedLufs;
    return -70.0f;
}

float applyFocusModifier(MusicalRole role, BalanceFocus focus, float baseOffsetLu) noexcept
{
    if (role == MusicalRole::LeadVocal || role == MusicalRole::Unassigned)
        return baseOffsetLu;

    const bool vocal = isVocalRole(role);
    switch (focus)
    {
        case BalanceFocus::VocalDominant:
            // Tuck non-vocals by -1.2 LU relative to Lead Vocal; keep backing vocals slightly closer
            return vocal ? (baseOffsetLu + 0.3f) : (baseOffsetLu - 1.2f);

        case BalanceFocus::InstrumentalDominant:
            // Elevate instrumental & drums by +1.5 LU relative to Lead Vocal
            return vocal ? (baseOffsetLu - 0.5f) : (baseOffsetLu + 1.5f);

        case BalanceFocus::Balanced:
        case BalanceFocus::CustomReference:
        default:
            return baseOffsetLu;
    }
}
} // namespace

BalanceReport BalanceEngine::computeBalance(
    const engine::EngineAnalysisSnapshot& snapshot,
    MusicGenre genre,
    BalanceFocus focus,
    const CustomBalanceProfile* customProfile)
{
    BalanceReport report;
    report.genre = genre;
    report.focus = focus;
    report.section = snapshot.activeSection;

    const auto& genreProfile = getGenreBalanceProfile(genre);

    // 1. Select the strongest active assigned feed as the relative anchor
    int bestPriority = -1;
    float bestLufs = -100.0f;

    for (int i = 0; i < BusLayoutConfig::kMaxAuxBuses; ++i)
    {
        const auto& feed = snapshot.feeds[static_cast<size_t>(i)];
        if (!feed.connected || feed.role == MusicalRole::Unassigned)
            continue;

        const float lufs = getEffectiveLufs(feed.metrics);
        if ((!feed.metrics.integratedValid && !feed.metrics.shortTermValid)
            || (feed.metrics.activeDurationSec <= 0.05 && lufs <= -65.0f))
            continue;

        const int prio = getMusicalRoleInfo(feed.role).anchorPriority;
        if (prio > bestPriority || (prio == bestPriority && lufs > bestLufs))
        {
            bestPriority = prio;
            bestLufs = lufs;
            report.anchorFeedIndex = i;
            report.anchorRole = feed.role;
            report.anchorMeasuredLufs = lufs;
        }
    }

    // 2. Determine anchor's nominal offset in the selected profile
    auto getTargetOffsetForRole = [&](MusicalRole role) -> RoleTargetOffset
    {
        const size_t idx = static_cast<size_t>(role);
        RoleTargetOffset rt = genreProfile.roleTargets[idx];
        if ((focus == BalanceFocus::CustomReference || genre == MusicGenre::Personalizado) && customProfile != nullptr)
            rt.targetOffsetLu = customProfile->roleOffsetsLu[idx];
        else
            rt.targetOffsetLu = applyFocusModifier(role, focus, rt.targetOffsetLu);
        return rt;
    };

    const float anchorProfileOffset = (report.anchorFeedIndex >= 0)
        ? getTargetOffsetForRole(report.anchorRole).targetOffsetLu
        : 0.0f;

    // 3. Compute relative recommendations for every feed
    double stabilitySum = 0.0;
    double minimumFeedActiveDuration = std::numeric_limits<double>::max();
    int evaluatedCount = 0;
    int clippingCount = 0;

    float beatSubEnergy = -100.0f;
    float sub808Energy = -100.0f;
    bool hasBeat = false;
    bool has808OrBass = false;

    for (int i = 0; i < BusLayoutConfig::kMaxAuxBuses; ++i)
    {
        const auto& feed = snapshot.feeds[static_cast<size_t>(i)];
        auto& rec = report.recommendations[static_cast<size_t>(i)];

        rec.feedIndex = i;
        rec.name = feed.customLabel.isNotEmpty() ? feed.customLabel : BusLayoutConfig::getDefaultFeedLabel(i);
        rec.role = feed.role;
        rec.isConnected = feed.connected;
        rec.clipping = feed.metrics.clipping;

        const float lufs = getEffectiveLufs(feed.metrics);
        const bool hasSignal = feed.connected
            && (feed.metrics.integratedValid || feed.metrics.shortTermValid)
            && (feed.metrics.activeDurationSec > 0.05 || lufs > -65.0f);
        rec.isActive = hasSignal;
        rec.measuredLufs = lufs;

        if (!hasSignal || feed.role == MusicalRole::Unassigned || report.anchorFeedIndex < 0)
        {
            rec.status = BalanceStatus::Inactive;
            rec.targetLufs = lufs;
            rec.adjustmentDb = 0.0f;
            continue;
        }

        ++evaluatedCount;
        stabilitySum += static_cast<double>(feed.metrics.signalStability);
        minimumFeedActiveDuration = std::min(minimumFeedActiveDuration, feed.metrics.activeDurationSec);
        if (rec.clipping)
            ++clippingCount;

        const auto targetInfo = getTargetOffsetForRole(feed.role);
        const float relativeOffset = targetInfo.targetOffsetLu - anchorProfileOffset;

        // Small perceptual compensation for high-crest percussive elements (> 14 dB crest)
        float crestCompDb = 0.0f;
        if (feed.metrics.crestFactorDb > genreProfile.expectedCrestMaxDb)
            crestCompDb = -0.5f;

        rec.targetLufs = report.anchorMeasuredLufs + relativeOffset + crestCompDb;
        rec.adjustmentDb = rec.targetLufs - rec.measuredLufs;
        rec.toleranceDb = targetInfo.toleranceDb;
        rec.isAnchor = (i == report.anchorFeedIndex);

        if (rec.adjustmentDb < -rec.toleranceDb)
        {
            rec.status = BalanceStatus::TooHigh;
            report.dominantElements.push_back(rec.name + " (" + getMusicalRoleInfo(rec.role).displayName + ")");
        }
        else if (rec.adjustmentDb > rec.toleranceDb)
        {
            rec.status = BalanceStatus::TooLow;
            report.lowElements.push_back(rec.name + " (" + getMusicalRoleInfo(rec.role).displayName + ")");
        }
        else
        {
            rec.status = BalanceStatus::Balanced;
        }

        // Track low-end masking and stereo/phase diagnostics
        if (feed.role == MusicalRole::Beat)
        {
            hasBeat = true;
            beatSubEnergy = feed.metrics.bandEnergyDb[static_cast<size_t>(dsp::SpectralBand::Sub)];
        }
        else if (feed.role == MusicalRole::Sub808 || feed.role == MusicalRole::Bass)
        {
            has808OrBass = true;
            sub808Energy = std::max(sub808Energy, feed.metrics.bandEnergyDb[static_cast<size_t>(dsp::SpectralBand::Sub)]);
        }

        if (rec.clipping)
        {
            rec.diagnosticNote = "Pico de muestra o inter-sample estimado >= 0 dBFS; revisar margen.";
            report.imbalances.push_back(rec.name + ": pico >= 0 dBFS estimado; reducir ganancia de entrada y verificar con medidor true-peak dedicado.");
        }
        else if (feed.channelCount > 1 && feed.metrics.monoCompatibilityDb < -3.0f)
        {
            rec.diagnosticNote = "Riesgo de cancelacion en mono";
            report.imbalances.push_back(rec.name + ": baja compatibilidad mono (" + juce::String(feed.metrics.monoCompatibilityDb, 1) + " dB).");
        }
    }

    if (hasBeat && has808OrBass && beatSubEnergy > -24.0f && sub808Energy > -24.0f
        && std::abs(beatSubEnergy - sub808Energy) < 3.5f)
    {
        report.imbalances.push_back("Posible enmascaramiento Subgrave (20-60 Hz) entre Beat y Bajo/808.");
    }

    // 4. Compute recommendation confidence (0..100%)
    if (evaluatedCount == 0)
    {
        report.confidencePercent = 0.0f;
    }
    else
    {
        const float durationFactor = std::min(1.0f, static_cast<float>(minimumFeedActiveDuration / 10.0));
        const float stabilityFactor = static_cast<float>(stabilitySum / static_cast<double>(evaluatedCount));
        const float multiFeedFactor = (evaluatedCount >= 2) ? 1.0f : 0.65f;
        const float clipPenalty = (clippingCount > 0) ? 0.90f : 1.0f;

        report.confidencePercent = juce::jlimit(
            0.0f, 100.0f,
            100.0f * (0.45f * durationFactor + 0.35f * stabilityFactor + 0.20f * multiFeedFactor) * clipPenalty);
    }

    return report;
}

} // namespace cray::blueprint::balance
