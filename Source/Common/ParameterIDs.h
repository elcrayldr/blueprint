#pragma once

#include <juce_core/juce_core.h>

namespace cray::blueprint::ParamIDs
{

inline const juce::String genre        { "genre" };
inline const juce::String focus        { "focus" };
inline const juce::String section      { "section" };
inline const juce::String analyzing    { "analyzing" };
inline const juce::String muteMainOut  { "muteMainOut" };

inline juce::String busRole(int auxIndex)
{
    return "busRole_" + juce::String(auxIndex);
}

} // namespace cray::blueprint::ParamIDs
