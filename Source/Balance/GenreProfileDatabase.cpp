#include "Balance/GenreProfileDatabase.h"

namespace cray::blueprint::balance
{

namespace
{
using RoleArr = std::array<RoleTargetOffset, static_cast<size_t>(MusicalRole::Count)>;

RoleArr makeRoleTargets(
    float beat, float leadVocal, float dblMain, float dblL, float dblR,
    float backing, float adlibs, float kick, float snare, float hihats,
    float perc, float bass, float sub808, float melody, float pads,
    float guitars, float piano, float other)
{
    RoleArr arr {};
    arr[static_cast<size_t>(MusicalRole::Unassigned)]    = { 0.0f, 2.0f };
    arr[static_cast<size_t>(MusicalRole::Beat)]          = { beat, 1.5f };
    arr[static_cast<size_t>(MusicalRole::LeadVocal)]     = { leadVocal, 1.2f };
    arr[static_cast<size_t>(MusicalRole::DoubleMain)]    = { dblMain, 1.8f };
    arr[static_cast<size_t>(MusicalRole::DoubleLeft)]    = { dblL, 2.0f };
    arr[static_cast<size_t>(MusicalRole::DoubleRight)]   = { dblR, 2.0f };
    arr[static_cast<size_t>(MusicalRole::BackingVocals)] = { backing, 2.0f };
    arr[static_cast<size_t>(MusicalRole::Adlibs)]        = { adlibs, 2.5f };
    arr[static_cast<size_t>(MusicalRole::Kick)]          = { kick, 1.5f };
    arr[static_cast<size_t>(MusicalRole::Snare)]         = { snare, 1.8f };
    arr[static_cast<size_t>(MusicalRole::HiHats)]        = { hihats, 2.5f };
    arr[static_cast<size_t>(MusicalRole::Percussion)]    = { perc, 2.5f };
    arr[static_cast<size_t>(MusicalRole::Bass)]          = { bass, 1.8f };
    arr[static_cast<size_t>(MusicalRole::Sub808)]        = { sub808, 1.5f };
    arr[static_cast<size_t>(MusicalRole::Melody)]        = { melody, 2.0f };
    arr[static_cast<size_t>(MusicalRole::Pads)]          = { pads, 2.5f };
    arr[static_cast<size_t>(MusicalRole::Guitars)]       = { guitars, 2.0f };
    arr[static_cast<size_t>(MusicalRole::Piano)]         = { piano, 2.0f };
    arr[static_cast<size_t>(MusicalRole::Other)]         = { other, 2.5f };
    return arr;
}

const std::array<GenreBalanceProfile, static_cast<size_t>(MusicGenre::Count)>& buildGenreDatabase()
{
    static const std::array<GenreBalanceProfile, static_cast<size_t>(MusicGenre::Count)> db = {{
        // 1. Reggaeton comercial: Voz principal al frente (+3.0 LU sobre Beat), adlibs contenidos, low-end sólido
        { MusicGenre::ReggaetonComercial, "Reggaeton comercial",
          makeRoleTargets(-3.0f, 0.0f, -5.5f, -7.5f, -7.5f, -5.0f, -7.0f, -2.0f, -4.0f, -9.5f, -7.5f, -3.5f, -3.0f, -6.5f, -10.0f, -7.5f, -7.0f, -8.5f),
          6.0f, 12.0f },

        // 2. Reggaeton underground: Beat y pegada más arriba frente a la voz (+1.5 LU voz sobre beat)
        { MusicGenre::ReggaetonUnderground, "Reggaeton underground",
          makeRoleTargets(-1.5f, 0.0f, -5.0f, -7.0f, -7.0f, -5.5f, -6.5f, -1.0f, -3.0f, -8.5f, -6.5f, -2.5f, -2.0f, -6.0f, -9.5f, -7.5f, -7.0f, -8.0f),
          6.5f, 13.0f },

        // 3. Trap: 808 y Kick protagonistas, Hi-hats presentes, voz clara (+2.0 LU sobre Beat)
        { MusicGenre::Trap, "Trap",
          makeRoleTargets(-2.0f, 0.0f, -5.5f, -7.5f, -7.5f, -6.0f, -5.5f, -1.5f, -3.0f, -7.5f, -8.0f, -3.5f, -1.5f, -7.0f, -10.5f, -8.0f, -7.5f, -8.5f),
          6.0f, 13.5f },

        // 4. Trap melodico: Melodía/Pads y coros/dobles más cercanos a la voz
        { MusicGenre::TrapMelodico, "Trap melodico",
          makeRoleTargets(-2.2f, 0.0f, -4.5f, -6.5f, -6.5f, -4.5f, -6.0f, -2.0f, -3.5f, -8.5f, -8.5f, -3.5f, -2.0f, -5.5f, -8.5f, -6.5f, -6.5f, -8.0f),
          6.0f, 13.0f },

        // 5. Drill: 808 deslizante y hi-hats muy definidos, voz firme al frente
        { MusicGenre::Drill, "Drill",
          makeRoleTargets(-1.8f, 0.0f, -5.5f, -7.5f, -7.5f, -6.0f, -6.0f, -1.2f, -2.8f, -6.5f, -7.5f, -3.0f, -1.2f, -7.5f, -10.5f, -8.5f, -7.5f, -8.5f),
          6.5f, 14.0f },

        // 6. Boom bap: Kick y Snare con pegada clásica, Beat más integrado con la voz (+1.2 LU)
        { MusicGenre::BoomBap, "Boom bap",
          makeRoleTargets(-1.2f, 0.0f, -5.0f, -7.0f, -7.0f, -5.5f, -7.0f, -0.8f, -1.8f, -8.5f, -7.5f, -2.5f, -3.5f, -5.5f, -9.0f, -6.5f, -5.5f, -7.5f),
          8.0f, 15.0f },

        // 7. Hip-hop moderno: Balance pulido entre voz principal (+2.2 LU) y pegada
        { MusicGenre::HipHopModerno, "Hip-hop moderno",
          makeRoleTargets(-2.2f, 0.0f, -5.2f, -7.2f, -7.2f, -5.2f, -6.2f, -1.5f, -3.0f, -8.0f, -7.8f, -3.0f, -2.0f, -6.5f, -9.5f, -7.0f, -6.8f, -8.0f),
          6.5f, 13.0f },

        // 8. R&B: Voz principal y coros muy ricos y protagonistas, graves cálidos
        { MusicGenre::RnB, "R&B",
          makeRoleTargets(-3.0f, 0.0f, -4.5f, -6.0f, -6.0f, -3.8f, -7.5f, -2.5f, -4.2f, -9.5f, -8.5f, -3.0f, -3.5f, -6.0f, -8.0f, -6.5f, -5.8f, -8.0f),
          7.0f, 14.0f },

        // 9. Pop: Voz muy al frente (+3.2 LU), coros amplios, estructura brillante
        { MusicGenre::Pop, "Pop",
          makeRoleTargets(-3.2f, 0.0f, -4.8f, -6.2f, -6.2f, -4.2f, -7.5f, -2.2f, -3.5f, -8.5f, -8.0f, -3.5f, -4.0f, -5.8f, -8.5f, -6.2f, -6.0f, -8.0f),
          6.0f, 12.5f },

        // 10. Rock: Guitarras y batería densas, voz integrada (+1.5 LU sobre Beat/banda)
        { MusicGenre::Rock, "Rock",
          makeRoleTargets(-1.5f, 0.0f, -5.5f, -7.0f, -7.0f, -5.0f, -8.0f, -1.5f, -2.0f, -7.5f, -7.5f, -2.5f, -6.0f, -5.0f, -8.5f, -2.5f, -5.5f, -7.5f),
          7.5f, 14.5f },

        // 11. Blues: Dinámica orgánica amplia, guitarras/piano casi al nivel vocal
        { MusicGenre::Blues, "Blues",
          makeRoleTargets(-1.2f, 0.0f, -6.0f, -7.5f, -7.5f, -5.5f, -8.5f, -2.0f, -2.5f, -8.5f, -8.0f, -2.8f, -7.0f, -4.5f, -8.5f, -2.2f, -3.5f, -7.0f),
          9.0f, 17.0f },

        // 12. Soul: Voz cálida protagonista, coros orgánicos, bajo melódico
        { MusicGenre::Soul, "Soul",
          makeRoleTargets(-2.4f, 0.0f, -5.0f, -6.5f, -6.5f, -4.0f, -8.0f, -2.2f, -3.2f, -8.8f, -7.5f, -2.8f, -5.5f, -5.2f, -8.0f, -4.8f, -4.8f, -7.5f),
          8.0f, 15.5f },

        // 13. Electronica: Kick/Bajo/Beat dominantes, voz integrada (+1.0 LU)
        { MusicGenre::Electronica, "Electronica",
          makeRoleTargets(-1.0f, 0.0f, -5.0f, -6.5f, -6.5f, -5.0f, -7.0f, -0.5f, -2.5f, -7.0f, -6.5f, -2.0f, -2.0f, -4.5f, -7.0f, -6.5f, -6.0f, -7.0f),
          5.5f, 11.5f },

        // 14. Afrobeat: Percusión y groove equilibrados, voz clara (+2.2 LU)
        { MusicGenre::Afrobeat, "Afrobeat",
          makeRoleTargets(-2.2f, 0.0f, -5.2f, -7.0f, -7.0f, -4.8f, -6.8f, -1.8f, -3.5f, -7.5f, -5.0f, -2.8f, -3.5f, -5.5f, -8.5f, -6.0f, -6.2f, -7.5f),
          7.0f, 13.5f },

        // 15. Personalizado: Base neutra editable
        { MusicGenre::Personalizado, "Personalizado",
          makeRoleTargets(-2.0f, 0.0f, -5.0f, -7.0f, -7.0f, -5.0f, -7.0f, -2.0f, -3.5f, -8.5f, -7.5f, -3.0f, -3.0f, -6.0f, -9.0f, -6.5f, -6.5f, -8.0f),
          6.0f, 14.0f }
    }};
    return db;
}

const std::array<FactoryPreset, 8>& buildFactoryPresets()
{
    static const std::array<FactoryPreset, 8> presets = {{
        { "Reggaeton comercial vocal dominante", MusicGenre::ReggaetonComercial,   BalanceFocus::VocalDominant },
        { "Reggaeton underground equilibrado",    MusicGenre::ReggaetonUnderground, BalanceFocus::Balanced },
        { "Trap vocal dominante",                 MusicGenre::Trap,                 BalanceFocus::VocalDominant },
        { "Trap instrumental dominante",          MusicGenre::Trap,                 BalanceFocus::InstrumentalDominant },
        { "Boom bap clasico",                     MusicGenre::BoomBap,              BalanceFocus::Balanced },
        { "R&B vocal",                            MusicGenre::RnB,                  BalanceFocus::VocalDominant },
        { "Blues organico",                       MusicGenre::Blues,                BalanceFocus::Balanced },
        { "Pop comercial",                        MusicGenre::Pop,                  BalanceFocus::VocalDominant }
    }};
    return presets;
}
} // namespace

const GenreBalanceProfile& getGenreBalanceProfile(MusicGenre genre)
{
    const auto& db = buildGenreDatabase();
    const auto idx = static_cast<size_t>(genre);
    if (idx < db.size())
        return db[idx];
    return db[0];
}

const std::array<FactoryPreset, 8>& getFactoryPresets()
{
    return buildFactoryPresets();
}

} // namespace cray::blueprint::balance
