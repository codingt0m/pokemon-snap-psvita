// The 51 achievements of RetroAchievements' set for the game (game 10155), checked in the game's own memory.
// Only the conditions are here: names, texts and pictures stay outside Git, see tools/make_trophies.py.
// Bit n is RetroAchievements' number 70533 + n, and trophy n of the console's pack.
// Names of the game's functions are the decompilation's.
#pragma once
#include <cstdint>

namespace snap::achievements {

constexpr int COUNT = 51;
constexpr uint64_t bit(int n) { return 1ull << n; }

enum {
    SPECIES_20 = 0, SPECIES_40 = 1,
    SIGN = 2,             // of the Beach, then one per course up to the Valley
    COURSE = 8,           // the Tunnel open, then the next ones up to the Rainbow Cloud
    FOOD = 14, PESTER_BALL = 15, DASH_ENGINE = 16, FLUTE = 17,
    FIRST_PHOTO = 18,
    SPECIAL = 19,         // twelve special photos, see special_order
    POSE_1250 = 31, ABOVE_5000 = 32,
    BEST_OF = 33,         // ten Pokemon, see best_of
    SAME_POKEMON = 43,
    CHALLENGE = 44,       // seven courses
};

enum Course { BEACH, TUNNEL, VOLCANO, RIVER, CAVE, VALLEY, RAINBOW };

// A photo handed to the professor, once he has given its score.
struct Photo {
    int course, pokemon, special, pose, same_pokemon;
    int32_t total;
};

inline uint64_t from_photo(const Photo& p) {
    uint64_t got = 0;
    // 1000 and up: things that look like a Pokemon, one per course. 9999: nothing in the picture.
    if (p.pokemon >= 1000 && p.pokemon < 9999 && p.course >= BEACH && p.course <= VALLEY) got |= bit(SIGN + p.course);
    // The game's numbers (SpecialPokemonNames, from 1), in the achievements' order: Pikachu surfing, on a ball,
    // on a stump, speeding, with balloons, flying, Jigglypuff alone then in trio on stage, Magmar fighting,
    // Pidgey's gust, Graveler's dance, Mew.
    constexpr int special_order[12] = {1, 2, 5, 4, 3, 6, 8, 12, 11, 7, 9, 10};
    for (int i = 0; i < 12; i++) if (p.special == special_order[i]) got |= bit(SPECIAL + i);
    if (p.pose >= 1250) got |= bit(POSE_1250);
    if (p.total > 5000) got |= bit(ABOVE_5000);
    // Bulbasaur, Charmander, Squirtle, Lapras, Ditto (also when it looks like Bulbasaur, in the Cave), Porygon,
    // Articuno, Zapdos, Moltres, Mew.
    constexpr struct { int pokemon, total; } best_of[10] = {{1, 4000}, {4, 4000}, {7, 4000}, {131, 3000}, {132, 4000},
                                                            {137, 4000}, {144, 4500}, {145, 4500}, {146, 4500}, {151, 10000}};
    for (int i = 0; i < 10; i++) if (p.pokemon == best_of[i].pokemon && p.total >= best_of[i].total) got |= bit(BEST_OF + i);
    if (p.pokemon == 4 && p.same_pokemon > 1000) got |= bit(SAME_POKEMON);
    return got;
}

// The course's score in the challenge, which must beat the professor's (func_camera_check_801DF0D4).
inline uint64_t from_challenge(int course, int32_t score, int32_t goal) {
    return course >= BEACH && course <= RAINBOW && goal > 0 && score > goal ? bit(CHALLENGE + course) : 0;
}

// word(n): the 32-bit word at n in the saved game (UnkBigBoy in the decompilation).
template <class F>
uint64_t from_save(F word) {
    if (word(0x10) != 0x48414C5F || word(0x14) != 0x534E4150) return 0;  // "HAL_SNAP": not loaded yet otherwise
    uint64_t got = 0;
    const uint32_t flags = word(0x64);
    const int open = flags >> 29;  // last course the professor has given access to
    for (int i = 0; i < 6; i++) if (open > i) got |= bit(COURSE + i);
    if (flags & 0x8000) got |= bit(FOOD);
    if (flags & 0x4000) got |= bit(PESTER_BALL);
    if (flags & 0x2000) got |= bit(FLUTE);
    if (flags & 0x0400) got |= bit(DASH_ENGINE);
    int species = 0;  // with a photo in the report: 63 Pokemon, before the six signs
    for (int i = 0; i < 63; i++) species += word(0x184 + i * 0x3A0) != 0xFFFFFFFF;
    if (species >= 20) got |= bit(SPECIES_20);
    if (species >= 40) got |= bit(SPECIES_40);
    return got;
}

}  // namespace snap::achievements
