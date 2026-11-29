#pragma once

#include "Common/GenreProfile.h"
#include "Common/MusicalRole.h"
#include <array>
#include <juce_core/juce_core.h>

namespace cray::blueprint::balance
{

struct RoleTargetOffset
{
    float targetOffsetLu = 0.0f; // Relative to LeadVocal anchor (0.0 LU)
    float toleranceDb = 1.5f;
};

struct GenreBalanceProfile
{
    MusicGenre genre = MusicGenre::ReggaetonComercial;
    juce::String name;
    std::array<RoleTargetOffset, static_cast<size_t>(MusicalRole::Count)> roleTargets {};
    float expectedCrestMinDb = 6.0f;
    float expectedCrestMaxDb = 14.0f;
};

struct FactoryPreset
{
    juce::String name;
    MusicGenre genre;
    BalanceFocus focus;
};

const GenreBalanceProfile& getGenreBalanceProfile(MusicGenre genre);
const std::array<FactoryPreset, 8>& getFactoryPresets();

} // namespace cray::blueprint::balance
