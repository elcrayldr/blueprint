#pragma once

#include "Balance/BalanceEngine.h"
#include "Balance/ProfileManager.h"
#include "Common/BusLayoutConfig.h"
#include "Common/GenreProfile.h"
#include "Common/MusicalRole.h"
#include "Common/ParameterIDs.h"
#include "Engine/AnalysisEngine.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>

namespace cray::blueprint
{

/**
 * Lock-free runtime telemetry published by the audio thread for each analysis feed.
 * Expanded in Phase 2 with full LUFS, Crest Factor, Spectral Bands, and M/S metrics.
 */
struct FeedRuntimeAtomics
{
    std::atomic<bool> connected { false };
    std::atomic<bool> active { false };
    std::atomic<int> channelCount { 0 };
    std::atomic<float> rmsDb { -100.0f };
    std::atomic<float> peakDb { -100.0f };
    std::atomic<bool> clipping { false };
};

struct FeedSnapshot
{
    int feedIndex = 0;
    bool connected = false;
    bool active = false;
    int channelCount = 0;
    float rmsDb = -100.0f;
    float peakDb = -100.0f;
    bool clipping = false;
    MusicalRole role = MusicalRole::Unassigned;
    juce::String customLabel;
};

class CrayLdrMixBlueprintProcessor : public juce::AudioProcessor
{
public:
    CrayLdrMixBlueprintProcessor();
    ~CrayLdrMixBlueprintProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }
    const juce::AudioProcessorValueTreeState& getAPVTS() const { return apvts; }

    FeedSnapshot getFeedSnapshot(int auxIndex) const;
    std::array<FeedSnapshot, BusLayoutConfig::kMaxAuxBuses> getAllFeedSnapshots() const;
    engine::EngineAnalysisSnapshot getEngineSnapshot() const;
    balance::BalanceReport getBalanceReport() const;
    balance::ProfileManager& getProfileManager() noexcept { return profileManager; }
    void applyFactoryPreset(int presetIndex);

    void setFeedCustomLabel(int auxIndex, const juce::String& label);
    juce::String getFeedCustomLabel(int auxIndex) const;

    void resetAnalysisMetrics();

    void setEditorSize(int width, int height);
    juce::Point<int> getEditorSize() const;

    double getCurrentSampleRate() const noexcept { return currentSampleRate.load(std::memory_order_relaxed); }

private:
    static BusesProperties createBusesProperties();
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;
    engine::AnalysisEngine analysisEngine;
    balance::ProfileManager profileManager;
    std::array<FeedRuntimeAtomics, BusLayoutConfig::kMaxAuxBuses> feedAtomics;
    std::array<juce::String, BusLayoutConfig::kMaxAuxBuses> customLabels;
    mutable juce::CriticalSection labelLock;

    std::atomic<double> currentSampleRate { 44100.0 };
    std::atomic<int> editorWidth { BusLayoutConfig::kDefaultEditorWidth };
    std::atomic<int> editorHeight { BusLayoutConfig::kDefaultEditorHeight };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CrayLdrMixBlueprintProcessor)
};

} // namespace cray::blueprint
