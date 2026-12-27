// Each of the 51 conditions, met and just missed. Compiled and run by run.sh.
#include <cstdio>
#include <map>

#include "achievements.hpp"

using namespace snap::achievements;

static int failures;
static uint64_t seen;
static void expect(uint64_t got, uint64_t wanted, const char* what) {
    seen |= wanted;
    if (got != wanted) failures++, printf("%s: %013llX instead of %013llX\n", what, (unsigned long long)got, (unsigned long long)wanted);
}
static uint64_t ra(int number) { return bit(number - 70533); }  // RetroAchievements' numbers, as in its guide

int main() {
    std::map<uint32_t, uint32_t> save;
    auto word = [&](uint32_t at) { return save.count(at) ? save[at] : 0u; };
    auto empty = [&] {
        save = {{0x10, 0x48414C5F}, {0x14, 0x534E4150}};
        for (int i = 0; i < 69; i++) save[0x184 + i * 0x3A0] = 0xFFFFFFFF;
    };
    save.clear(), save[0x64] = ~0u;
    expect(from_save(word), 0, "no saved game");
    empty();
    expect(from_save(word), 0, "new game");
    for (int open = 1; open <= 6; open++) {
        save[0x64] = open << 29;
        uint64_t wanted = 0;
        for (int i = 0; i < open; i++) wanted |= ra(70541 + i);
        expect(from_save(word), wanted, "courses");
    }
    const struct { uint32_t flag; int number; } items[] = {{1 << 15, 70547}, {1 << 14, 70548}, {1 << 10, 70549}, {1 << 13, 70550}};
    for (auto& i : items) save[0x64] = i.flag, expect(from_save(word), ra(i.number), "item");
    save[0x64] = ~0u >> 3 & ~(1u << 15 | 1u << 14 | 1u << 13 | 1u << 10);
    expect(from_save(word), 0, "other flags");
    empty();
    for (int i = 63; i < 69; i++) save[0x184 + i * 0x3A0] = 0;  // signs are no species
    for (int n = 1; n <= 63; n++) {
        save[0x184 + (n - 1) * 0x3A0] = 0;
        expect(from_save(word), (n >= 20 ? ra(70533) : 0) | (n >= 40 ? ra(70534) : 0), "species");
    }

    const int signs[] = {1004, 1010, 1028, 1022, 1018, 1035};
    for (int i = 0; i < 6; i++) expect(from_photo({i, signs[i], 0, 0, 0, 0}), ra(70535 + i), "sign");
    expect(from_photo({BEACH, 9999, 0, 0, 0, 0}), 0, "empty photo");
    const int special[] = {1, 2, 5, 4, 3, 6, 8, 12, 11, 7, 9, 10};
    for (int i = 0; i < 12; i++) expect(from_photo({BEACH, 25, special[i], 0, 0, 0}), ra(70552 + i), "special");
    expect(from_photo({BEACH, 25, 0, 1249, 0, 5000}), 0, "just below");
    expect(from_photo({BEACH, 25, 0, 1250, 0, 0}), ra(70564), "pose");
    expect(from_photo({BEACH, 25, 0, 0, 0, 5001}), ra(70565), "above 5000");
    const struct { int pokemon, total, number; } best[] = {{1, 4000, 70566}, {4, 4000, 70567}, {7, 4000, 70568}, {131, 3000, 70569}, {132, 4000, 70570},
        {137, 4000, 70571}, {144, 4500, 70572}, {145, 4500, 70573}, {146, 4500, 70574}, {151, 10000, 70575}};
    for (auto& b : best) {
        const uint64_t high = b.total > 5000 ? ra(70565) : 0;
        expect(from_photo({CAVE, b.pokemon, 0, 0, 0, b.total}), ra(b.number) | high, "best of");
        expect(from_photo({CAVE, b.pokemon, 0, 0, 0, b.total - 1}), high, "best of, one point short");
    }
    expect(from_photo({VOLCANO, 4, 0, 0, 1001, 0}), ra(70576), "same Pokemon");
    expect(from_photo({VOLCANO, 4, 0, 0, 1000, 0}), 0, "same Pokemon, 1000");
    expect(from_photo({VOLCANO, 7, 0, 0, 1001, 0}), 0, "same Pokemon, another");
    for (int i = 0; i < 7; i++) {
        expect(from_challenge(i, 1001, 1000), ra(70577 + i), "challenge");
        expect(from_challenge(i, 1000, 1000), 0, "challenge, equal");
    }
    expect(from_challenge(7, 1001, 1000) | from_challenge(0, 1, 0), 0, "no such challenge");
    seen |= ra(70551);  // the first photo: in the running game, see snap_look
    if (seen != bit(COUNT) - 1) failures++, printf("not covered: %013llX\n", (unsigned long long)(~seen & (bit(COUNT) - 1)));
    printf("[check] achievements: %d failures\n", failures);
    return failures != 0;
}
