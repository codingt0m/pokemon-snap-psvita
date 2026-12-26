#pragma once
// The game's button pictures, with the Vita's buttons instead. Known by a hash of their texels: nothing
// of the game's art is here, the buttons are drawn from shapes, four times finer than the originals.
// Which button does what: get_input in vita/snap.cpp.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace snap {

constexpr int kButtonScale = 4;

inline float segment(float x, float y, float ax, float ay, float bx, float by) {
    const float dx = bx - ax, dy = by - ay;
    const float t = std::clamp(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy), 0.0f, 1.0f);
    return std::hypot(x - ax - t * dx, y - ay - t * dy);
}

// Distance to the middle of the symbol's line, in the game's pixels from the button's centre.
inline float symbol(char button, float x, float y) {
    switch (button) {
        case 'A': return std::min(segment(x, y, -2.3f, -2.3f, 2.3f, 2.3f), segment(x, y, -2.3f, 2.3f, 2.3f, -2.3f));
        case 'B': return std::fabs(std::hypot(x, y) - 2.7f);
        case 'D': return std::fabs(std::max(std::fabs(x), std::fabs(y)) - 2.2f);
        case 'Z': return std::min(segment(x, y, -1.4f, -2.6f, -1.4f, 2.6f), segment(x, y, -1.4f, 2.6f, 1.8f, 2.6f));  // L
        case 'R': return std::min({segment(x, y, -1.6f, -2.6f, -1.6f, 2.6f), segment(x, y, -1.6f, -2.6f, 0.7f, -2.6f),
                                   segment(x, y, 0.7f, -2.6f, 1.6f, -1.8f), segment(x, y, 1.6f, -1.8f, 1.6f, -0.9f),
                                   segment(x, y, 1.6f, -0.9f, 0.7f, 0.0f), segment(x, y, 0.7f, 0.0f, -1.6f, 0.0f),
                                   segment(x, y, 0.0f, 0.0f, 1.8f, 2.6f)});
        default: {  // the left stick, pushed to one side
            const float s = button == '<' ? -x : x;
            return std::min(segment(s, y, -0.8f, -2.2f, 1.6f, 0.0f), segment(s, y, -0.8f, 2.2f, 1.6f, 0.0f));
        }
    }
}

// px: w x h texels, R in the low byte. True if they are one of the pictures; out is then kButtonScale times larger.
inline bool vita_button(const uint32_t* px, int w, int h, std::vector<uint32_t>& out) {
    static const struct { uint64_t hash; char button; bool pressed; } known[] = {
        {0x47AB910F98DAEBDAULL, 'A', false}, {0xC617A5B6F07ED2CBULL, 'A', true},
        {0xB86CFFCD81C6D5AEULL, 'B', false}, {0x18CD1BFC6DD71E07ULL, 'B', true},
        {0x2A2A8C4BD98768A9ULL, 'D', false}, {0x281F573941A1B5CFULL, 'D', true},  // C down
        {0xB319A8DC3D754073ULL, '<', false}, {0xDA6DD09C6F305BF6ULL, '<', true},
        {0xEC62D19D4D17AB11ULL, '>', false}, {0xB1C82E26B02F8676ULL, '>', true},
        {0xF6FCF7266F01B6DCULL, 'R', false}, {0x49DDDE2351CA6A72ULL, 'R', true},
        {0xB8DB67AF2F6DE391ULL, 'Z', false}, {0x7A24C6717BB13A9EULL, 'Z', true},
        // The same buttons on a ride's pictures: camera up, dash, photo, Pester Ball, apple, flute.
        {0xB5E178106539F296ULL, 'Z', false}, {0xEC6294ECE6B5E685ULL, 'R', false}, {0x9EDFE9F3ED20358BULL, 'A', false},
        {0x6833882118C637A6ULL, 'B', false}, {0x81E1E1C9D92DDE1CULL, 'A', false}, {0x7ED91A44792F0EC3ULL, 'D', false},
    };
    // A ride's messages read the 12x12 pictures with two more empty rows and columns: not part of the hash.
    // The options' banner has its buttons inside one picture, drawn in pieces: where they are in each piece.
    static const struct { uint64_t hash; char button; float x, y; } banner[] = {
        {0x5AC32D023FB7EE4AULL, 'A', 5.5f, 5.5f}, {0xE43CFFFACAC41670ULL, 'A', 5.5f, -4.5f},
        {0x65A651B57CD75565ULL, 'B', 31.5f, 5.5f}, {0xF14668F3D27C8BCDULL, 'B', 31.5f, -4.5f},
        {0xF481C22E4A42CA5BULL, 'B', -0.5f, 5.5f}, {0xED0ECF67F694A104ULL, 'B', -0.5f, -4.5f},
    };
    const bool piece = w == 32 && h == 10;
    if (!piece && (w != h || (w != 12 && w != 14 && w != 28))) return false;
    const int n = w == 14 ? 12 : w, rows = piece ? h : n;
    uint64_t hash = 0xCBF29CE484222325ULL;
    for (int y = 0; y < rows; y++)
        for (int x = 0; x < n; x++) hash = (hash ^ (px[y * w + x] >> 24 ? px[y * w + x] : 0)) * 0x100000001B3ULL;
    const auto* found = std::find_if(std::begin(known), std::end(known), [&](auto& k) { return k.hash == hash; });
    const auto* in_banner = std::find_if(std::begin(banner), std::end(banner), [&](auto& k) { return piece && k.hash == hash; });
    if (found == std::end(known) && in_banner == std::end(banner)) return false;
    if (piece) found = known;  // not pressed

    const char button = piece ? in_banner->button : found->button;
    const bool shoulder = button == 'Z' || button == 'R', small = w < 28;  // nothing under the button
    const float centre = found->pressed ? 6.5f : 5.5f, centre_x = piece ? in_banner->x : centre, centre_y = piece ? in_banner->y : centre, radius = found->pressed ? 5.2f : 5.5f;
    const float light = found->pressed ? 0.75f : 1.0f;
    static const float cross[3] = {130, 180, 240}, circle[3] = {245, 95, 95}, square[3] = {240, 140, 205}, white[3] = {245, 245, 245};
    const float* ink = button == 'A' ? cross : button == 'B' ? circle : button == 'D' ? square : white;
    const int W = w * kButtonScale, H = h * kButtonScale;
    out.resize((size_t)W * H);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const float u = (x + 0.5f) / kButtonScale, v = (y + 0.5f) / kButtonScale;
            float c[4] = {0, 0, 0, 0};
            if (!small) {  // the picture under the button
                const float fx = std::clamp(u - 0.5f, 0.0f, w - 1.0f), fy = std::clamp(v - 0.5f, 0.0f, piece && centre_y < 0 ? 0.0f : h - 1.0f);  // the banner ends there
                const int x0 = (int)fx, y0 = (int)fy, x1 = std::min(x0 + 1, w - 1), y1 = std::min(y0 + 1, h - 1);
                const float a = fx - x0, b = fy - y0;
                const struct { int x, y; float weight; } from[4] = {{x0, y0, (1 - a) * (1 - b)}, {x1, y0, a * (1 - b)}, {x0, y1, (1 - a) * b}, {x1, y1, a * b}};
                for (auto& f : from) {
                    const uint32_t p = px[f.y * w + f.x];
                    const bool old = piece && std::hypot(f.x + 0.5f - centre_x, f.y + 0.5f - centre_y) < 6.3f;  // the old button
                    const float alpha = old ? 0 : f.weight * (float)(p >> 24) / 255.0f;
                    for (int i = 0; i < 3; i++) c[i] += alpha * (float)(p >> (i * 8) & 255);
                    c[3] += alpha;
                }
                if (c[3] > 0) for (int i = 0; i < 3; i++) c[i] /= c[3];
            }
            // Lays a colour over what is there; edge: distance inside the shape.
            auto lay = [&](float edge, float r, float g, float b) {
                const float k = std::clamp(edge * kButtonScale + 0.5f, 0.0f, 1.0f), alpha = k + c[3] * (1 - k);
                const float ink_part = alpha > 0 ? k / alpha : 0, rgb[3] = {r, g, b};
                for (int i = 0; i < 3; i++) c[i] += (rgb[i] - c[i]) * ink_part;
                c[3] = alpha;
            };
            const float dx = u - centre_x, dy = v - centre_y;
            // Shoulder buttons are rounded squares, the others discs.
            const float qx = std::max(std::fabs(dx) - radius + 1.8f, 0.0f), qy = std::max(std::fabs(dy) - radius + 1.8f, 0.0f);
            const float inside = shoulder ? 1.8f - std::hypot(qx, qy) : radius - std::hypot(dx, dy);
            const float shade = light * (1.0f - 0.06f * (dx + dy));
            lay(inside, 125 * shade, 128 * shade, 138 * shade);
            lay(inside - 0.7f, 44 * shade, 46 * shade, 54 * shade);
            lay(0.6f - symbol(button, dx, dy), ink[0] * light, ink[1] * light, ink[2] * light);
            uint32_t p = (uint32_t)std::lround(c[3] * 255) << 24;
            for (int i = 0; i < 3; i++) p |= (uint32_t)std::lround(std::clamp(c[i], 0.0f, 255.0f)) << (i * 8);
            out[(size_t)y * W + x] = p;
        }
    return true;
}

// The options' texts are pictures too, and call the zoom button Z: L on the Vita. px as above, changed in place.
inline void vita_letter(uint32_t* px, int w, int h) {
    // Where the Z is in each piece of a French text. Two are cut in half by the edge between two pieces.
    static const struct { uint64_t hash; int x, y; } known[] = {
        {0x4F4AB5AAE091C2C4ULL, 28, 3},
        {0x3226A47E9538E242ULL, -4, 3},
        {0x176202C89181FDDCULL, 6, 3},
        {0x61039FDA0AE4BBBFULL, 30, 16},
        {0xB59CBED097F3B077ULL, -2, 16},
        {0xAE45D845016D07A2ULL, 21, 3},
        {0x44CC5CF94554A31BULL, 11, 0},
    };
    if ((w != 32 || h != 30) && (w != 20 || h != 10)) return;
    uint64_t hash = 0xCBF29CE484222325ULL;
    for (int i = 0; i < w * h; i++) hash = (hash ^ (px[i] >> 24 ? px[i] : 0)) * 0x100000001B3ULL;
    const auto* found = std::find_if(std::begin(known), std::end(known), [&](auto& k) { return k.hash == hash; });
    if (found == std::end(known)) return;
    // The Z's 5x10 texels: its last two rows are the foot of the L.
    for (int y = 0; y < 8; y++)
        for (int x = std::max(0, -found->x); x < 5 && found->x + x < w; x++)
            px[(found->y + y) * w + found->x + x] = (x == 0 ? (y == 0 ? 13u : 255u) : x == 1 && y > 0 ? 60u : 0u) << 24 | 0xFFFFFF;
}

}  // namespace snap
