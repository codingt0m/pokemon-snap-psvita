// The photos of the menus at the size the game renders them. Its processor halves each one (280x210 to
// 140x105, or 104x78 to 52x39) into strips, which it then shows. The strips are kept here unhalved, for the
// renderer to show instead. Same idea as "Photo Detail" in Snap64Recomp.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <map>
#include <mutex>
#include <vector>

namespace snap {

class FinePhotos {
    struct Strip { int width, height; unsigned age; std::vector<uint16_t> texels; };  // the size once halved
    std::mutex lock;
    std::map<uint32_t, Strip> strips;  // by the address of the halved one
    unsigned added = 0;

public:
    // The picture at from, stride pixels wide, is about to be halved into width x height pixels at to.
    void add(const uint8_t* rdram, uint32_t from, int stride, uint32_t to, int width, int height) {
        if (width <= 0 || height <= 0 || width > 160 || height > 120 || stride < width * 2 || stride > 320) return;
        from &= 0x7FFFFE, to &= 0x7FFFFE;
        if (from + stride * height * 4 > 0x800000) return;
        Strip s{width, height, added, {}};
        for (int y = 0; y < height * 2; y++)
            for (int x = 0; x < width * 2; x++) s.texels.push_back(*reinterpret_cast<const uint16_t*>(rdram + ((from + (y * stride + x) * 2) ^ 2)));
        std::lock_guard guard(lock);
        added++;
        strips[to] = std::move(s);
        // At most 4 MiB. A photo whose strips are gone shows as on the N64.
        if (strips.size() > 256) {
            auto oldest = strips.begin();
            for (auto i = strips.begin(); i != strips.end(); ++i) if (i->second.age < oldest->second.age) oldest = i;
            strips.erase(oldest);
        }
    }

    // The game shows width x height texels (R in the low byte) from this address. If they are a strip, halved,
    // gives twice as many each way. The game reuses its memory: the texels themselves are compared.
    bool find(uint32_t address, const uint32_t* shown, int width, int height, std::vector<uint32_t>& out) {
        std::lock_guard guard(lock);
        const auto found = strips.find(address & 0x7FFFFE);
        if (found == strips.end()) return false;
        const Strip& s = found->second;
        if (width < s.width || height < s.height) return false;
        auto texel = [&](int x, int y) { return s.texels[y * s.width * 2 + x]; };
        for (int y = 0; y < s.height; y++)
            for (int x = 0; x < s.width; x++)
                for (int c = 0; c < 3; c++) {
                    const int shift = 11 - 5 * c;
                    int sum = 0;
                    for (int i = 0; i < 4; i++) sum += texel(x * 2 + i % 2, y * 2 + i / 2) >> shift & 31;
                    if (std::abs(sum / 4 - (int)(shown[y * width + x] >> (8 * c + 3) & 31)) > 1) return false;
                }
        out.resize(width * height * 4);
        for (int y = 0; y < height * 2; y++)
            for (int x = 0; x < width * 2; x++) {
                // Past the photo, its edge again.
                const uint16_t t = texel(x < s.width * 2 ? x : s.width * 2 - 1, y < s.height * 2 ? y : s.height * 2 - 1);
                uint32_t colour = 0xFF000000;
                for (int c = 0; c < 3; c++) colour |= (t >> (11 - 5 * c) & 31) * 255u / 31 << (8 * c);
                out[y * width * 2 + x] = colour;
            }
        return true;
    }
};

inline FinePhotos fine_photos;

}  // namespace snap
