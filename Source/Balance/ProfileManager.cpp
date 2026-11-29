#include "Balance/ProfileManager.h"

namespace cray::blueprint::balance
{

ProfileManager::ProfileManager()
{
    activeProfile = createFromGenre("Personalizado Base", MusicGenre::ReggaetonComercial);
}

CustomBalanceProfile ProfileManager::createFromGenre(const juce::String& name, MusicGenre baseGenre)
{
    CustomBalanceProfile p;
    p.name = name.isNotEmpty() ? name : "Mi Perfil";
    p.baseGenre = baseGenre;

    const auto& base = getGenreBalanceProfile(baseGenre);
    for (size_t i = 0; i < base.roleTargets.size(); ++i)
        p.roleOffsetsLu[i] = base.roleTargets[i].targetOffsetLu;

    return p;
}

void ProfileManager::setActiveCustomProfile(const CustomBalanceProfile& profile)
{
    const juce::ScopedLock sl(profileLock);
    activeProfile = profile;
}

CustomBalanceProfile ProfileManager::getActiveCustomProfile() const
{
    const juce::ScopedLock sl(profileLock);
    return activeProfile;
}

std::vector<CustomBalanceProfile> ProfileManager::getSavedProfiles() const
{
    const juce::ScopedLock sl(profileLock);
    return savedProfiles;
}

void ProfileManager::saveProfile(const CustomBalanceProfile& profile)
{
    const juce::ScopedLock sl(profileLock);
    for (auto& existing : savedProfiles)
    {
        if (existing.name == profile.name)
        {
            existing = profile;
            return;
        }
    }
    savedProfiles.push_back(profile);
}

bool ProfileManager::loadProfileByName(const juce::String& name)
{
    const juce::ScopedLock sl(profileLock);
    for (const auto& p : savedProfiles)
    {
        if (p.name == name)
        {
            activeProfile = p;
            return true;
        }
    }
    return false;
}

juce::String ProfileManager::exportProfileToJson(const CustomBalanceProfile& profile)
{
    auto* root = new juce::DynamicObject();
    root->setProperty("name", profile.name);
    root->setProperty("baseGenre", getGenreInfo(profile.baseGenre).id);

    auto* offsets = new juce::DynamicObject();
    const auto& roles = getAllMusicalRoles();
    for (size_t i = 0; i < roles.size(); ++i)
        offsets->setProperty(roles[i].id, profile.roleOffsetsLu[i]);

    root->setProperty("roleOffsetsLu", juce::var(offsets));
    return juce::JSON::toString(juce::var(root), false);
}

bool ProfileManager::importProfileFromJson(const juce::String& jsonText, CustomBalanceProfile& outProfile)
{
    const auto parsed = juce::JSON::parse(jsonText);
    if (!parsed.isObject())
        return false;

    const auto* obj = parsed.getDynamicObject();
    if (obj == nullptr)
        return false;

    const juce::String name = obj->getProperty("name").toString();
    const juce::String genreId = obj->getProperty("baseGenre").toString();

    MusicGenre resolvedGenre = MusicGenre::Personalizado;
    for (const auto& g : getAllGenres())
    {
        if (juce::String(g.id) == genreId)
        {
            resolvedGenre = g.genre;
            break;
        }
    }

    outProfile = createFromGenre(name.isNotEmpty() ? name : "Importado", resolvedGenre);

    const auto offsetsVar = obj->getProperty("roleOffsetsLu");
    if (auto* offsetsObj = offsetsVar.getDynamicObject())
    {
        const auto& roles = getAllMusicalRoles();
        for (size_t i = 0; i < roles.size(); ++i)
        {
            if (offsetsObj->hasProperty(roles[i].id))
                outProfile.roleOffsetsLu[i] = static_cast<float>(offsetsObj->getProperty(roles[i].id));
        }
    }

    return true;
}

} // namespace cray::blueprint::balance
