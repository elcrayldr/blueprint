#include "Common/MusicalRole.h"

namespace cray::blueprint
{

namespace
{
constexpr std::array<MusicalRoleInfo, static_cast<size_t>(MusicalRole::Count)> kRoleTable = {{
    { MusicalRole::Unassigned,    "unassigned",    "Sin asignar",     RoleCategory::None,               0 },
    { MusicalRole::Beat,          "beat",          "Beat",            RoleCategory::FullInstrumental, 85 },
    { MusicalRole::LeadVocal,     "lead_vocal",    "Voz principal",   RoleCategory::Vocals,             100 },
    { MusicalRole::DoubleMain,    "double_main",   "Doble principal", RoleCategory::Vocals,             40 },
    { MusicalRole::DoubleLeft,    "double_left",   "Doble izquierda", RoleCategory::Vocals,             30 },
    { MusicalRole::DoubleRight,   "double_right",  "Doble derecha",   RoleCategory::Vocals,             30 },
    { MusicalRole::BackingVocals, "backing_vocals","Coros",           RoleCategory::Vocals,             45 },
    { MusicalRole::Adlibs,        "adlibs",        "Adlibs",          RoleCategory::Vocals,             25 },
    { MusicalRole::Kick,          "kick",          "Kick",            RoleCategory::DrumsAndPercussion, 80 },
    { MusicalRole::Snare,         "snare",         "Snare",           RoleCategory::DrumsAndPercussion, 65 },
    { MusicalRole::HiHats,        "hi_hats",       "Hi-hats",         RoleCategory::DrumsAndPercussion, 35 },
    { MusicalRole::Percussion,    "percussion",    "Percusion",       RoleCategory::DrumsAndPercussion, 40 },
    { MusicalRole::Bass,          "bass",          "Bajo",            RoleCategory::LowEnd,             70 },
    { MusicalRole::Sub808,        "sub_808",       "808",             RoleCategory::LowEnd,             75 },
    { MusicalRole::Melody,        "melody",        "Melodia",         RoleCategory::HarmonicAndMelodic, 50 },
    { MusicalRole::Pads,          "pads",          "Pads",            RoleCategory::HarmonicAndMelodic, 35 },
    { MusicalRole::Guitars,       "guitars",       "Guitarras",       RoleCategory::HarmonicAndMelodic, 55 },
    { MusicalRole::Piano,         "piano",         "Piano",           RoleCategory::HarmonicAndMelodic, 55 },
    { MusicalRole::Other,         "other",         "Otros",           RoleCategory::Other,              20 }
}};
} // namespace

const std::array<MusicalRoleInfo, static_cast<size_t>(MusicalRole::Count)>& getAllMusicalRoles()
{
    return kRoleTable;
}

const MusicalRoleInfo& getMusicalRoleInfo(MusicalRole role)
{
    const auto idx = static_cast<size_t>(role);
    if (idx < kRoleTable.size())
        return kRoleTable[idx];

    return kRoleTable[0];
}

juce::StringArray getMusicalRoleDisplayNames()
{
    juce::StringArray names;
    for (const auto& info : kRoleTable)
        names.add(juce::String::fromUTF8(info.displayName));
    return names;
}

MusicalRole musicalRoleFromIndex(int index)
{
    if (index >= 0 && index < static_cast<int>(MusicalRole::Count))
        return static_cast<MusicalRole>(index);
    return MusicalRole::Unassigned;
}

} // namespace cray::blueprint
