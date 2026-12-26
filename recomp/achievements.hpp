// No achievements in this version: the same interface, which awards nothing.
#pragma once
#include <cstdint>

namespace snap::achievements {

constexpr int COUNT = 0;
constexpr uint64_t bit(int) { return 0; }
enum { FIRST_PHOTO = 0 };

struct Photo {
    int course, pokemon, special, pose, same_pokemon;
    int32_t total;
};

inline uint64_t from_photo(const Photo&) { return 0; }
inline uint64_t from_challenge(int, int32_t, int32_t) { return 0; }
template <class F>
uint64_t from_save(F) { return 0; }

}  // namespace snap::achievements
