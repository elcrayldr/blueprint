#pragma once

#include "Balance/GenreProfileDatabase.h"
#include "Balance/ProfileManager.h"
#include "Common/BusLayoutConfig.h"
#include "Common/GenreProfile.h"
#include "Common/MusicalRole.h"
#include "Engine/AnalysisEngine.h"

#include <array>
#include <juce_core/juce_core.h>
#include <vector>

namespace cray::blueprint::balance
{

enum class BalanceStatus : int
{
    Inactive = 0,
    Balanced,
    TooHigh,
    TooLow
};

struct FeedBalanceRecommendation
{
    int feedIndex = 0;
    juce::String name;
    MusicalRole role = MusicalRole::Unassigned;
    bool isConnected = false;
    bool isActive = false;
    bool isAnchor = false;
    bool clipping = false;

    float measuredLufs = -70.0f;
    float targetLufs = -70.0f;
    float adjustmentDb = 0.0f; // targetLufs - measuredLufs (positive = turn up, negative = turn down)
    float toleranceDb = 1.5f;

    BalanceStatus status = BalanceStatus::Inactive;
    juce::String diagnosticNote;
};

struct BalanceReport
{
    MusicGenre genre = MusicGenre::ReggaetonComercial;
    BalanceFocus focus = BalanceFocus::VocalDominant;
    SongSection section = SongSection::FullSong;

    int anchorFeedIndex = -1;
    MusicalRole anchorRole = MusicalRole::Unassigned;
    float anchorMeasuredLufs = -70.0f;
    float confidencePercent = 0.0f; // 0 .. 100

    std::array<FeedBalanceRecommendation, BusLayoutConfig::kMaxAuxBuses> recommendations {};
    std::vector<juce::String> dominantElements;
    std::vector<juce::String> lowElements;
    std::vector<juce::String> imbalances;
};

/**
 * Intelligent relative pre-mix balance engine.
 * Computes per-element dB adjustments relative to the active mix anchor
 * using perceptual loudness (Integrated/Short-Term LUFS), crest factor,
 * spectral masking checks, and stereo/mono compatibility diagnostics.
 */
class BalanceEngine
{
public:
    static BalanceReport computeBalance(
        const engine::EngineAnalysisSnapshot& snapshot,
        MusicGenre genre,
        BalanceFocus focus,
        const CustomBalanceProfile* customProfile = nullptr);
};

} // namespace cray::blueprint::balance
