#pragma once

#include <juce_core/juce_core.h>
#include <array>

namespace cray::blueprint
{

/**
 * Musical function assigned to an analysis input bus or feed.
 * Covers all 18 initial functions specified for CRAY LDR MIX BLUEPRINT,
 * plus Unassigned for unused buses.
 */
enum class MusicalRole : int
{
    Unassigned = 0,
    Beat,
    LeadVocal,
    DoubleMain,
    DoubleLeft,
    DoubleRight,
    BackingVocals,
    Adlibs,
    Kick,
    Snare,
    HiHats,
    Percussion,
    Bass,
    Sub808,
    Melody,
    Pads,
    Guitars,
    Piano,
    Other,
    Count
};

enum class RoleCategory : int
{
    None = 0,
    FullInstrumental,
    Vocals,
    DrumsAndPercussion,
    LowEnd,
    HarmonicAndMelodic,
    Other
};

struct MusicalRoleInfo
{
    MusicalRole role;
    const char* id;
    const char* displayName;
    RoleCategory category;
    int anchorPriority; // Higher value = stronger candidate as balance anchor
};

const std::array<MusicalRoleInfo, static_cast<size_t>(MusicalRole::Count)>& getAllMusicalRoles();
const MusicalRoleInfo& getMusicalRoleInfo(MusicalRole role);
juce::StringArray getMusicalRoleDisplayNames();
MusicalRole musicalRoleFromIndex(int index);

} // namespace cray::blueprint
