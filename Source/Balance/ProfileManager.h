#pragma once

#include "Balance/GenreProfileDatabase.h"
#include "Common/GenreProfile.h"
#include "Common/MusicalRole.h"
#include <array>
#include <juce_core/juce_core.h>
#include <vector>

namespace cray::blueprint::balance
{

struct CustomBalanceProfile
{
    juce::String name { "Mi Perfil" };
    MusicGenre baseGenre = MusicGenre::ReggaetonComercial;
    std::array<float, static_cast<size_t>(MusicalRole::Count)> roleOffsetsLu {};
};

/**
 * Manages user-defined custom balance profiles, including creation from a base genre,
 * per-role offset editing, and JSON export/import.
 */
class ProfileManager
{
public:
    ProfileManager();

    static CustomBalanceProfile createFromGenre(const juce::String& name, MusicGenre baseGenre);

    void setActiveCustomProfile(const CustomBalanceProfile& profile);
    const CustomBalanceProfile& getActiveCustomProfile() const noexcept { return activeProfile; }

    void saveProfile(const CustomBalanceProfile& profile);
    bool loadProfileByName(const juce::String& name);
    const std::vector<CustomBalanceProfile>& getSavedProfiles() const noexcept { return savedProfiles; }

    static juce::String exportProfileToJson(const CustomBalanceProfile& profile);
    static bool importProfileFromJson(const juce::String& jsonText, CustomBalanceProfile& outProfile);

private:
    CustomBalanceProfile activeProfile;
    std::vector<CustomBalanceProfile> savedProfiles;
};

} // namespace cray::blueprint::balance
