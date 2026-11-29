#include "Engine/AnalysisEngine.h"
#include <algorithm>

namespace cray::blueprint::engine
{

void AnalysisEngine::prepare(double sampleRate) noexcept
{
    fs = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    samplesPerPublish = std::max(256, static_cast<int>(fs / 30.0));
    publishCounter = 0;

    for (auto& slot : slots)
    {
        slot.fullSongAnalyzer.prepare(fs);
        slot.sectionAnalyzer.prepare(fs);
    }

    resetAll();
}

void AnalysisEngine::resetAll() noexcept
{
    // Reset is consumed on the audio thread to avoid racing the analyzers.
    resetRequested.store(true, std::memory_order_release);
}

void AnalysisEngine::resetSection(SongSection section) noexcept
{
    if (section == SongSection::FullSong)
    {
        selectedSection.store(static_cast<int>(SongSection::FullSong), std::memory_order_relaxed);
        resetAll();
        return;
    }

    selectedSection.store(static_cast<int>(section), std::memory_order_relaxed);
    sectionResetRequested.store(true, std::memory_order_release);
}

void AnalysisEngine::setSelectedSection(SongSection section) noexcept
{
    selectedSection.store(static_cast<int>(section), std::memory_order_relaxed);
}

SongSection AnalysisEngine::getSelectedSection() const noexcept
{
    const int idx = selectedSection.load(std::memory_order_relaxed);
    if (idx >= 0 && idx < static_cast<int>(SongSection::Count))
        return static_cast<SongSection>(idx);
    return SongSection::FullSong;
}

void AnalysisEngine::beginAudioBlock(bool isAnalyzing, int numSamples) noexcept
{
    if (resetRequested.exchange(false, std::memory_order_acq_rel))
    {
        totalAnalyzedSamples = 0.0;
        publishCounter = 0;
        for (auto& slot : slots)
        {
            slot.fullSongAnalyzer.reset();
            slot.sectionAnalyzer.reset();
            slot.latestMetrics = dsp::ChannelMetrics {};
        }
        if (snapshotLock.tryEnter())
        {
            publishedSnapshot = EngineAnalysisSnapshot {};
            snapshotLock.exit();
        }
    }

    if (sectionResetRequested.exchange(false, std::memory_order_acq_rel))
        for (auto& slot : slots)
            slot.sectionAnalyzer.reset();

    currentAnalyzing.store(isAnalyzing, std::memory_order_relaxed);

    const int sec = selectedSection.load(std::memory_order_relaxed);
    if (sec != lastPreparedSection.load(std::memory_order_relaxed))
    {
        lastPreparedSection.store(sec, std::memory_order_relaxed);
        if (sec != static_cast<int>(SongSection::FullSong))
        {
            for (auto& slot : slots)
                slot.sectionAnalyzer.reset();
        }
    }

    if (isAnalyzing && numSamples > 0)
    {
        totalAnalyzedSamples += static_cast<double>(numSamples);
        publishCounter += numSamples;
    }
}

void AnalysisEngine::processFeedBlock(int feedIndex, bool connected, int channelCount,
                                      const float* left, const float* right, int numSamples) noexcept
{
    if (feedIndex < 0 || feedIndex >= BusLayoutConfig::kMaxAuxBuses)
        return;

    auto& slot = slots[static_cast<size_t>(feedIndex)];
    const bool wasConnected = slot.connected.exchange(connected, std::memory_order_relaxed);
    const int previousChannelCount = slot.channelCount.exchange(connected ? channelCount : 0,
                                                                std::memory_order_relaxed);

    if (!connected || left == nullptr || numSamples <= 0)
    {
        if (wasConnected)
        {
            slot.fullSongAnalyzer.reset();
            slot.sectionAnalyzer.reset();
            slot.latestMetrics = dsp::ChannelMetrics {};
        }
        return;
    }

    if (!wasConnected || previousChannelCount != channelCount)
    {
        slot.fullSongAnalyzer.reset();
        slot.sectionAnalyzer.reset();
        slot.latestMetrics = dsp::ChannelMetrics {};
    }

    if (!currentAnalyzing.load(std::memory_order_relaxed))
        return;

    slot.fullSongAnalyzer.processBlock(left, right, numSamples);
    if (getSelectedSection() != SongSection::FullSong)
        slot.sectionAnalyzer.processBlock(left, right, numSamples);
}

void AnalysisEngine::endAudioBlock() noexcept
{
    if (publishCounter < samplesPerPublish && currentAnalyzing.load(std::memory_order_relaxed))
        return;

    publishCounter = 0;

    // Never block the audio thread if the UI is currently copying its snapshot.
    if (!snapshotLock.tryEnter())
        return;

    auto& out = publishedSnapshot;

    out.isAnalyzing = currentAnalyzing.load(std::memory_order_relaxed);
    out.activeSection = getSelectedSection();
    out.elapsedAnalysisSec = totalAnalyzedSamples / fs;
    out.analysisProgress = static_cast<float>(std::min(1.0, out.elapsedAnalysisSec / kTargetReliableSeconds));

    int connCount = 0;
    int actCount = 0;
    double avgLufs = 0.0;

    const bool useSectionAnalyzer = (out.activeSection != SongSection::FullSong);

    for (int i = 0; i < BusLayoutConfig::kMaxAuxBuses; ++i)
    {
        auto& slot = slots[static_cast<size_t>(i)];
        auto& feedSnap = out.feeds[static_cast<size_t>(i)];

        feedSnap.feedIndex = i;
        feedSnap.connected = slot.connected.load(std::memory_order_relaxed);
        feedSnap.channelCount = slot.channelCount.load(std::memory_order_relaxed);

        if (feedSnap.connected)
        {
            ++connCount;
            feedSnap.metrics = useSectionAnalyzer
                ? slot.sectionAnalyzer.getMetrics()
                : slot.fullSongAnalyzer.getMetrics();

            if (feedSnap.metrics.isActive)
            {
                ++actCount;
                avgLufs += static_cast<double>(feedSnap.metrics.shortTermLufs);
            }
        }
        else
        {
            feedSnap.metrics = dsp::ChannelMetrics {};
        }
    }

    out.connectedFeedCount = connCount;
    out.activeFeedCount = actCount;

    // Heuristic section detection based on active density and average loudness
    if (actCount == 0)
    {
        out.detectedSection = SongSection::Intro;
    }
    else
    {
        const double meanLufs = avgLufs / static_cast<double>(actCount);
        if (actCount <= 2 && meanLufs < -28.0)
            out.detectedSection = SongSection::Intro;
        else if (actCount >= 4 && meanLufs > -18.0)
            out.detectedSection = SongSection::Chorus;
        else
            out.detectedSection = SongSection::Verse;
    }

    snapshotLock.exit();
}

EngineAnalysisSnapshot AnalysisEngine::readSnapshot() const noexcept
{
    const juce::ScopedLock sl(snapshotLock);
    return publishedSnapshot;
}

} // namespace cray::blueprint::engine
