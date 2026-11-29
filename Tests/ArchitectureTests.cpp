#include "Common/BusLayoutConfig.h"
#include "Common/GenreProfile.h"
#include "Common/MusicalRole.h"
#include "Common/ParameterIDs.h"
#include "Plugin/PluginProcessor.h"

#include <juce_core/juce_core.h>
#include <cmath>
#include <iostream>

using namespace cray::blueprint;

namespace
{
bool expect(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "[FAIL] " << message << "\n";
        return false;
    }
    return true;
}

bool testDomainTables()
{
    bool ok = true;
    ok &= expect(getMusicalRoleDisplayNames().size() == 19, "Expected 18 musical roles + Unassigned");
    ok &= expect(getGenreDisplayNames().size() == 15, "Expected 15 initial genres");
    ok &= expect(getFocusDisplayNames().size() == 4, "Expected 4 balance focus modes");
    ok &= expect(getSectionDisplayNames().size() == 7, "Expected FullSong + 6 sections");
    return ok;
}

bool testBusLayoutAndIsolation()
{
    bool ok = true;
    juce::ScopedJuceInitialiser_GUI juceInit;

    CrayLdrMixBlueprintProcessor processor;

    ok &= expect(processor.getBusCount(true) == 1 + BusLayoutConfig::kMaxAuxBuses,
                 "Expected 1 main input + 16 aux input buses");
    ok &= expect(processor.getBusCount(false) == 1,
                 "Expected 1 main output bus");

    // Enable Aux 1 and Aux 2, keep others disabled
    auto layout = processor.getBusesLayout();
    layout.inputBuses.getReference(1) = juce::AudioChannelSet::stereo();
    layout.inputBuses.getReference(2) = juce::AudioChannelSet::mono();
    ok &= expect(processor.isBusesLayoutSupported(layout), "Stereo + Mono aux layout should be supported");
    ok &= expect(processor.setBusesLayout(layout), "setBusesLayout should succeed");

    // Unsupported layout check (5.1 surround)
    auto badLayout = layout;
    badLayout.inputBuses.getReference(1) = juce::AudioChannelSet::create5point1();
    ok &= expect(!processor.isBusesLayoutSupported(badLayout), "5.1 aux layout should be rejected");

    // Enable analyzing and assign roles
    processor.getAPVTS().getParameter(ParamIDs::analyzing)->setValueNotifyingHost(1.0f);
    processor.getAPVTS().getParameter(ParamIDs::busRole(0))->setValueNotifyingHost(
        processor.getAPVTS().getParameter(ParamIDs::busRole(0))->convertTo0to1(static_cast<float>(MusicalRole::Beat)));
    processor.getAPVTS().getParameter(ParamIDs::busRole(1))->setValueNotifyingHost(
        processor.getAPVTS().getParameter(ParamIDs::busRole(1))->convertTo0to1(static_cast<float>(MusicalRole::LeadVocal)));

    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 512;
    processor.prepareToPlay(sampleRate, blockSize);

    // Total channels: Main(2) + Aux1(2) + Aux2(1) = 5 channels
    const int totalInChannels = processor.getTotalNumInputChannels();
    juce::AudioBuffer<float> buffer(totalInChannels, blockSize);
    buffer.clear();

    // Fill Main Input (ch 0, 1) with loud audio to verify Main Output is muted
    for (int s = 0; s < blockSize; ++s)
    {
        buffer.setSample(0, s, 0.8f);
        buffer.setSample(1, s, 0.8f);
    }

    // Fill Aux 1 (bus 1) with 0.5f sine wave (~ -9.03 dB RMS)
    auto aux1 = processor.getBusBuffer(buffer, true, 1);
    for (int s = 0; s < blockSize; ++s)
    {
        const float v = 0.5f * std::sin(2.0f * juce::MathConstants<float>::pi * 440.0f * static_cast<float>(s) / static_cast<float>(sampleRate));
        aux1.setSample(0, s, v);
        aux1.setSample(1, s, v);
    }

    // Fill Aux 2 (bus 2, mono) with 0.1f sine wave (~ -23.01 dB RMS)
    auto aux2 = processor.getBusBuffer(buffer, true, 2);
    for (int s = 0; s < blockSize; ++s)
    {
        const float v = 0.1f * std::sin(2.0f * juce::MathConstants<float>::pi * 1000.0f * static_cast<float>(s) / static_cast<float>(sampleRate));
        aux2.setSample(0, s, v);
    }

    juce::MidiBuffer midi;
    processor.processBlock(buffer, midi);

    // Verify Main Output is pure silence (zero duplication)
    const auto mainOut = processor.getBusBuffer(buffer, false, 0);
    ok &= expect(mainOut.getMagnitude(0, blockSize) == 0.0f, "Main output must be silent to prevent audio duplication");

    // Verify independent feed snapshots
    const auto snap0 = processor.getFeedSnapshot(0);
    const auto snap1 = processor.getFeedSnapshot(1);
    const auto snap2 = processor.getFeedSnapshot(2);

    ok &= expect(snap0.connected && snap0.active && snap0.channelCount == 2, "Aux 1 should be connected, active, stereo");
    ok &= expect(snap0.role == MusicalRole::Beat, "Aux 1 role should be Beat");
    ok &= expect(snap0.rmsDb > -11.0f && snap0.rmsDb < -7.5f, "Aux 1 RMS should be near -9 dB");

    ok &= expect(snap1.connected && snap1.active && snap1.channelCount == 1, "Aux 2 should be connected, active, mono");
    ok &= expect(snap1.role == MusicalRole::LeadVocal, "Aux 2 role should be LeadVocal");
    ok &= expect(snap1.rmsDb > -25.0f && snap1.rmsDb < -21.0f, "Aux 2 RMS should be near -23 dB");

    ok &= expect(!snap2.connected && !snap2.active, "Aux 3 should remain disconnected");

    // State persistence round-trip
    processor.setEditorSize(1280, 800);
    processor.setFeedCustomLabel(0, "Instrumental Principal");
    auto customProfile = balance::ProfileManager::createFromGenre("Perfil Persistente", MusicGenre::Trap);
    customProfile.roleOffsetsLu[static_cast<size_t>(MusicalRole::Beat)] = -4.2f;
    processor.getProfileManager().setActiveCustomProfile(customProfile);
    processor.getProfileManager().saveProfile(customProfile);
    juce::MemoryBlock stateData;
    processor.getStateInformation(stateData);

    CrayLdrMixBlueprintProcessor restored;
    restored.setStateInformation(stateData.getData(), static_cast<int>(stateData.getSize()));
    ok &= expect(restored.getEditorSize() == juce::Point<int>(1280, 800), "Editor size should restore");
    ok &= expect(restored.getFeedCustomLabel(0) == "Instrumental Principal", "Custom feed label should restore");
    ok &= expect(restored.getFeedSnapshot(0).role == MusicalRole::Beat, "Aux 1 role should restore");
    ok &= expect(restored.getProfileManager().getActiveCustomProfile().name == "Perfil Persistente",
                 "Active custom profile should persist in plugin state");
    ok &= expect(std::abs(restored.getProfileManager().getActiveCustomProfile().roleOffsetsLu[static_cast<size_t>(MusicalRole::Beat)] + 4.2f) < 0.01f,
                 "Active profile role offsets should persist in plugin state");
    ok &= expect(restored.getProfileManager().getSavedProfiles().size() == 1,
                 "Saved custom profiles should persist in plugin state");

    return ok;
}
} // namespace

int main()
{
    bool allPassed = true;
    allPassed &= testDomainTables();
    allPassed &= testBusLayoutAndIsolation();

    if (!allPassed)
        return 1;

    std::cout << "[PASS] All CRAY LDR MIX BLUEPRINT Phase 1 ArchitectureTests passed.\n";
    return 0;
}
