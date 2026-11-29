#include "Common/GenreProfile.h"

namespace cray::blueprint
{

namespace
{
constexpr std::array<GenreInfo, static_cast<size_t>(MusicGenre::Count)> kGenreTable = {{
    { MusicGenre::ReggaetonComercial,   "reggaeton_comercial",   "Reggaeton comercial" },
    { MusicGenre::ReggaetonUnderground, "reggaeton_underground", "Reggaeton underground" },
    { MusicGenre::Trap,                 "trap",                  "Trap" },
    { MusicGenre::TrapMelodico,         "trap_melodico",         "Trap melodico" },
    { MusicGenre::Drill,                "drill",                 "Drill" },
    { MusicGenre::BoomBap,              "boom_bap",              "Boom bap" },
    { MusicGenre::HipHopModerno,        "hip_hop_moderno",       "Hip-hop moderno" },
    { MusicGenre::RnB,                  "rnb",                   "R&B" },
    { MusicGenre::Pop,                  "pop",                   "Pop" },
    { MusicGenre::Rock,                 "rock",                  "Rock" },
    { MusicGenre::Blues,                "blues",                 "Blues" },
    { MusicGenre::Soul,                 "soul",                  "Soul" },
    { MusicGenre::Electronica,          "electronica",           "Electronica" },
    { MusicGenre::Afrobeat,             "afrobeat",              "Afrobeat" },
    { MusicGenre::Personalizado,        "personalizado",         "Personalizado" }
}};
} // namespace

const std::array<GenreInfo, static_cast<size_t>(MusicGenre::Count)>& getAllGenres()
{
    return kGenreTable;
}

const GenreInfo& getGenreInfo(MusicGenre genre)
{
    const auto idx = static_cast<size_t>(genre);
    if (idx < kGenreTable.size())
        return kGenreTable[idx];
    return kGenreTable[0];
}

juce::StringArray getGenreDisplayNames()
{
    juce::StringArray names;
    for (const auto& g : kGenreTable)
        names.add(juce::String::fromUTF8(g.displayName));
    return names;
}

juce::StringArray getFocusDisplayNames()
{
    return {
        "Vocal dominante",
        "Instrumental dominante",
        "Equilibrado",
        "Referencia personalizada"
    };
}

juce::StringArray getSectionDisplayNames()
{
    return {
        "Cancion completa",
        "Intro",
        "Verso",
        "Pre-estribillo",
        "Estribillo",
        "Puente",
        "Outro"
    };
}

} // namespace cray::blueprint
