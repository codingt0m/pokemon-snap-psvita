// A made-up picture, halved as the game does: its strips are found again at full size, other texels are not.
#include <cstdio>
#include "fine_photos.hpp"

int main() {
    constexpr int W = 52, H = 14, STRIDE = 320, ROWS = 10;  // the strip has 14 rows, the photo ends after 10
    constexpr uint32_t FROM = 0x100000, TO = 0x200000;
    std::vector<uint8_t> rdram(8 << 20);
    auto pixel = [&](int x, int y) -> uint16_t& { return *reinterpret_cast<uint16_t*>(&rdram[(FROM + (y * STRIDE + x) * 2) ^ 2]); };
    for (int y = 0; y < ROWS * 2; y++)
        for (int x = 0; x < W * 2; x++) pixel(x, y) = (x * 7 + y) % 32 << 11 | (x + y * 3) % 32 << 6 | (x * y) % 32 << 1 | 1;
    std::vector<uint32_t> shown(W * H, 0x12345678), out;
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < W; x++) {
            uint32_t colour = 0xFF000000;
            for (int c = 0; c < 3; c++) {
                int sum = 0;
                for (int i = 0; i < 4; i++) sum += pixel(x * 2 + i % 2, y * 2 + i / 2) >> (11 - 5 * c) & 31;
                colour |= (sum / 4) * 255 / 31 << (8 * c);
            }
            shown[y * W + x] = colour;
        }
    int errors = 0;
    auto check = [&](bool good, const char* what) { if (!good) errors++, printf("fine photos: %s\n", what); };
    auto& photos = snap::fine_photos;
    check(!photos.find(TO, shown.data(), W, H, out), "found before it was added");
    photos.add(rdram.data(), FROM, STRIDE, TO, W, ROWS);
    check(photos.find(TO | 0x80000000, shown.data(), W, H, out), "not found");
    check(out.size() == W * H * 4, "wrong size");
    if (out.size() == W * H * 4) {
        for (int c = 0; c < 3; c++) check((out[3 * W * 2 + 5] >> (8 * c) & 255) == (pixel(5, 3) >> (11 - 5 * c) & 31) * 255u / 31, "wrong texel");
        check(out[(H * 2 - 1) * W * 2 + 5] == out[(ROWS * 2 - 1) * W * 2 + 5], "the edge is not repeated");
    }
    check(!photos.find(TO + 8, shown.data(), W, H, out), "found at another address");
    shown[W + 3] ^= 0x80;
    check(!photos.find(TO, shown.data(), W, H, out), "found though the memory was reused");
    photos.add(rdram.data(), 0x7FFF00, STRIDE, TO + 0x100, W, ROWS);  // past the memory: ignored
    for (int i = 0; i < 256; i++) photos.add(rdram.data(), FROM, STRIDE, 0x300000 + i * 0x800, W, ROWS);
    shown[W + 3] ^= 0x80;
    check(!photos.find(TO, shown.data(), W, H, out), "the oldest is kept for ever");
    check(photos.find(0x300000, shown.data(), W, H, out), "a recent one is gone");
    printf("fine photos: %d errors\n", errors);
    return errors != 0;
}
