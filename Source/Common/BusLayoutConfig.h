#pragma once

#include "Common/MusicalRole.h"
#include <juce_core/juce_core.h>

namespace cray::blueprint
{

/**
 * Bus layout constants for the Single-Instance Multi-Bus VST3 architecture.
 * Bus 0 is Main In/Out (output silenced during analysis to prevent audio duplication).
 * Buses 1..16 are Auxiliary Stereo Input buses, each independently assignable to a MusicalRole.
 */
struct BusLayoutConfig
{
    static constexpr int kMainBusIndex = 0;
    static constexpr int kMaxAuxBuses = 16;
    static constexpr int kDefaultEditorWidth = 1080;
    static constexpr int kDefaultEditorHeight = 720;
    static constexpr int kMinEditorWidth = 820;
    static constexpr int kMinEditorHeight = 540;
    static constexpr int kMaxEditorWidth = 2400;
    static constexpr int kMaxEditorHeight = 1600;

    static juce::String getAuxBusName(int auxIndex)
    {
        return "Aux " + juce::String(auxIndex + 1);
    }

    static juce::String getDefaultFeedLabel(int auxIndex)
    {
        return "Canal " + juce::String(auxIndex + 1);
    }
};

/**
 * Decoupled feed descriptor so future IPC Sender feeds can share the exact same
 * DSP & Balance pipeline as VST3 Auxiliary Buses.
 */
struct AnalysisFeedDescriptor
{
    int feedIndex = 0;
    bool isConnected = false;
    bool isActive = false;
    int channelCount = 0;
    MusicalRole assignedRole = MusicalRole::Unassigned;
    juce::String customLabel;
};

} // namespace cray::blueprint
