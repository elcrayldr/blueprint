#pragma once

#include "Common/BusLayoutConfig.h"
#include "Common/GenreProfile.h"
#include "Common/MusicalRole.h"
#include "DSP/ChannelDspAnalyzer.h"

#include <array>
#include <atomic>
#include <juce_core/juce_core.h>

namespace cray::blueprint::engine
{

struct FeedAnalysisSnapshot
{
    int feedIndex = 0;
    bool connected = false;
    int channelCount = 0;
    MusicalRole role = MusicalRole::Unassigned;
    juce::String customLabel;
    dsp::ChannelMetrics metrics;
};

struct EngineAnalysisSnapshot
{
    bool isAnalyzing = false;
    SongSection activeSection = SongSection::FullSong;
    SongSection detectedSection = SongSection::Verse;
    double elapsedAnalysisSec = 0.0;
    float analysisProgress = 0.0f; // 0.0 .. 1.0 (1.0 at >= 12s of analysis)
    int connectedFeedCount = 0;
    int activeFeedCount = 0;
    std::array<FeedAnalysisSnapshot, BusLayoutConfig::kMaxAuxBuses> feeds {};
};

/**
 * Coordinates 16 independent ChannelDspAnalyzer feeds, section-aware analysis,
 * automatic section heuristic, and non-blocking snapshot publishing from the audio thread.
 * The audio thread only attempts the snapshot lock and skips a publish if the UI owns it.
 */
class AnalysisEngine
{
public:
    void prepare(double sampleRate) noexcept;
    void resetAll() noexcept;
    void resetSection(SongSection section) noexcept;

    void setSelectedSection(SongSection section) noexcept;
    SongSection getSelectedSection() const noexcept;

    // Called from audio thread only; snapshot publication never waits for the UI thread.
    void beginAudioBlock(bool isAnalyzing, int numSamples) noexcept;
    void processFeedBlock(int feedIndex, bool connected, int channelCount,
                          const float* left, const float* right, int numSamples) noexcept;
    void endAudioBlock() noexcept;

    // Called from UI / non-audio thread
    EngineAnalysisSnapshot readSnapshot() const noexcept;

private:
    static constexpr double kTargetReliableSeconds = 12.0;

    struct FeedSlot
    {
        dsp::ChannelDspAnalyzer fullSongAnalyzer;
        dsp::ChannelDspAnalyzer sectionAnalyzer;
        std::atomic<bool> connected { false };
        std::atomic<int> channelCount { 0 };
        dsp::ChannelMetrics latestMetrics {};
    };

    double fs = 48000.0;
    int samplesPerPublish = 1600; // ~30 Hz publish rate
    int publishCounter = 0;
    double totalAnalyzedSamples = 0.0;

    std::atomic<int> selectedSection { static_cast<int>(SongSection::FullSong) };
    std::atomic<int> lastPreparedSection { static_cast<int>(SongSection::FullSong) };
    std::atomic<bool> currentAnalyzing { false };

    std::array<FeedSlot, BusLayoutConfig::kMaxAuxBuses> slots;

    // The audio thread only attempts the lock; it never waits behind the UI thread.
    mutable juce::CriticalSection snapshotLock;
    EngineAnalysisSnapshot publishedSnapshot {};
    std::atomic<bool> resetRequested { false };
    std::atomic<bool> sectionResetRequested { false };
};

} // namespace cray::blueprint::engine
