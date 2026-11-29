#pragma once

#include <juce_core/juce_core.h>
#include <array>

namespace cray::blueprint
{

/**
 * 15 initial genres supported by CRAY LDR MIX BLUEPRINT.
 */
enum class MusicGenre : int
{
    ReggaetonComercial = 0,
    ReggaetonUnderground,
    Trap,
    TrapMelodico,
    Drill,
    BoomBap,
    HipHopModerno,
    RnB,
    Pop,
    Rock,
    Blues,
    Soul,
    Electronica,
    Afrobeat,
    Personalizado,
    Count
};

/**
 * Mix balance focus modes.
 */
enum class BalanceFocus : int
{
    VocalDominant = 0,
    InstrumentalDominant,
    Balanced,
    CustomReference,
    Count
};

/**
 * Song sections for segmented or full-song analysis.
 */
enum class SongSection : int
{
    FullSong = 0,
    Intro,
    Verse,
    PreChorus,
    Chorus,
    Bridge,
    Outro,
    Count
};

struct GenreInfo
{
    MusicGenre genre;
    const char* id;
    const char* displayName;
};

const std::array<GenreInfo, static_cast<size_t>(MusicGenre::Count)>& getAllGenres();
const GenreInfo& getGenreInfo(MusicGenre genre);
juce::StringArray getGenreDisplayNames();
juce::StringArray getFocusDisplayNames();
juce::StringArray getSectionDisplayNames();

} // namespace cray::blueprint
