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
    totalAnalyzedSamples = 0.0;
    publishCounter = 0;

    for (auto& slot : slots)
    {
        slot.fullSongAnalyzer.reset();
        slot.sectionAnalyzer.reset();
        slot.latestMetrics = dsp::ChannelMetrics {};
    }

    for (auto& buf : snapshotBuffers)
        buf = EngineAnalysisSnapshot {};
}

void AnalysisEngine::resetSection(SongSection section) noexcept
{
    if (section == SongSection::FullSong)
    {
        resetAll();
        return;
    }

    for (auto& slot : slots)
        slot.sectionAnalyzer.reset();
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
    slot.connected.store(connected, std::memory_order_relaxed);
    slot.channelCount.store(connected ? channelCount : 0, std::memory_order_relaxed);

    if (!connected || left == nullptr || numSamples <= 0)
        return;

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

    const int readIdx = activeReadIndex.load(std::memory_order_acquire);
    const int writeIdx = 1 - readIdx;
    auto& out = snapshotBuffers[static_cast<size_t>(writeIdx)];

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

    activeReadIndex.store(writeIdx, std::memory_order_release);
}

EngineAnalysisSnapshot AnalysisEngine::readSnapshot() const noexcept
{
    const int idx = activeReadIndex.load(std::memory_order_acquire);
    return snapshotBuffers[static_cast<size_t>(idx)];
}

} // namespace cray::blueprint::engine
