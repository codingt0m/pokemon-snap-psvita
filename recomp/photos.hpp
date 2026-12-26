// What Pokemon Snap reads back from its own drawing, computed on the processor because the GPU's
// result is out of reach in the middle of a picture. Method from psnap-3ds (n64_renderer.cpp:
// center_raster, center_copy, depth_raster), MIT License, Copyright (c) 2026 xXDankeyKongXx.
//
// Focus, in a course: after each Pokemon the game copies the 8x8 pixels at the centre of the screen
// into an 8-wide image. A Pokemon that changed half of them is in focus.
// Score, at Oak's: the game draws the photo again 64 pixels wide, copies the depths before each
// Pokemon, and counts those that changed. Images that narrow exist only in RDRAM here.
// The depths follow what the N64 does pixel by pixel.
// shortcut: see-through texels count as solid for the focus, which only needs half of 64 pixels.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace snap {

struct ClipVertex { float x, y, z, w, s = 0, t = 0; };  // s, t: texture coordinates

// The N64 divides by w * norm (gSPPerspNormalize) without its fraction: far from the camera, depths are uneven.
// x, y: the viewport's centre, in pixels. norm 0: exact.
struct Rounding { int norm = 0; float x = 0, y = 0; };

// The triangle, cut where it passes behind the camera, on width x height pixels, y down. Clip space has y up.
struct Outline {
    int n = 0;  // corners: 0, 3 or 4
    float x[4], y[4], iw[4], z[4], s[4], t[4];  // iw: 1/w, the others divided by w
    Outline(const ClipVertex (&c)[3], float width, float height, Rounding r = {}) {
        constexpr float NEAR_W = 0.01f;
        ClipVertex v[4];
        for (int i = 0; i < 3; i++) {
            const ClipVertex &a = c[i], &b = c[(i + 1) % 3];
            if (a.w >= NEAR_W) v[n++] = a;
            if ((a.w >= NEAR_W) != (b.w >= NEAR_W)) {
                const float k = (NEAR_W - a.w) / (b.w - a.w);
                v[n++] = {a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k, a.z + (b.z - a.z) * k, NEAR_W,
                          a.s + (b.s - a.s) * k, a.t + (b.t - a.t) * k};
            }
        }
        for (int i = 0; i < n; i++) {
            iw[i] = 1.0f / v[i].w;
            x[i] = (v[i].x * iw[i] + 1.0f) * width * 0.5f;
            y[i] = (1.0f - v[i].y * iw[i]) * height * 0.5f;
            z[i] = v[i].z * iw[i];
            if (r.norm) {
                const float k = v[i].w * r.norm / std::max(std::floor(v[i].w * r.norm), 1.0f);
                x[i] = r.x + (x[i] - r.x) * k, y[i] = r.y + (y[i] - r.y) * k, z[i] *= k;
            }
            s[i] = v[i].s * iw[i], t[i] = v[i].t * iw[i];
        }
    }
};

// Calls pixel(x, y, 1/w) for each pixel centre of the triangle inside [x0, x1) x [y0, y1).
template <class F>
void cover(const ClipVertex (&t)[3], float width, float height, int x0, int y0, int x1, int y1, F pixel) {
    const Outline o(t, width, height);
    const int n = o.n;
    const float *sx = o.x, *sy = o.y, *iw = o.iw;
    if (n < 3) return;
    const auto [left, right] = std::minmax_element(sx, sx + n);
    const auto [top, bottom] = std::minmax_element(sy, sy + n);
    if (*right <= x0 || *left >= x1 || *bottom <= y0 || *top >= y1) return;
    x0 = (int)std::max((float)x0, std::floor(*left)), x1 = (int)std::min((float)x1, std::ceil(*right));
    y0 = (int)std::max((float)y0, std::floor(*top)), y1 = (int)std::min((float)y1, std::ceil(*bottom));
    for (int k = 1; k + 1 < n; k++) {
        const int b = k, c = k + 1;
        const float area = (sx[b] - sx[0]) * (sy[c] - sy[0]) - (sy[b] - sy[0]) * (sx[c] - sx[0]);
        if (std::fabs(area) < 1e-6f) continue;
        const float inverse = 1.0f / area;
        for (int y = y0; y < y1; y++) {
            for (int x = x0; x < x1; x++) {
                const float px = x + 0.5f, py = y + 0.5f;
                const float k0 = ((sx[b] - px) * (sy[c] - py) - (sy[b] - py) * (sx[c] - px)) * inverse;
                const float k1 = ((sx[c] - px) * (sy[0] - py) - (sy[c] - py) * (sx[0] - px)) * inverse;
                const float k2 = 1.0f - k0 - k1;
                if (k0 < 0 || k1 < 0 || k2 < 0) continue;
                pixel(x, y, k0 * iw[0] + k1 * iw[b] + k2 * iw[c]);
            }
        }
    }
}

// A 64x48 photo being scored, drawn as the N64's RDP draws: corners on quarters of a pixel, eight samples per
// pixel, and a pixel is written as soon as one is covered. The game compares depths for equality, so the rules
// for edges matter: they depend on how much of a pixel is covered already and on how steep the depth is.
struct ScoreImage {
    static constexpr int W = 64, H = 48;
    enum Mode { SMOOTH = 0x8, CUT_OUT = 0x1000, READS = 0x40, COVERAGE = 0x300, KIND = 0xC00, FORCED = 0x4000 };  // of othermode_l
    uint32_t depths = 0;            // the scene's depths in RDRAM, the 12 Pokemon's come next
    uint8_t slopes[13][W * H] = {}; // the two bits of each depth that only the RDP sees
    uint8_t covered[W * H] = {};    // eighths of each pixel, minus one

    void clear(uint32_t address) {
        depths = address;
        memset(slopes, 0, sizeof slopes);
        memset(covered, 7, sizeof covered);
    }

    // Depths have 18 bits: 3 of exponent and 11 of mantissa are kept, then 4 for the slope.
    static uint16_t pack(uint32_t z, int slope) {
        uint32_t e = 0;
        while (e < 7 && (z >> (17 - e) & 1)) e++;
        return (uint16_t)(e << 13 | (z >> (e < 6 ? 6 - e : 0) & 0x7FF) << 2 | slope >> 2);
    }
    static int32_t unpack(uint16_t v) {
        const int e = v >> 13;
        return (0x40000 - (0x40000 >> e)) + ((v >> 2 & 0x7FF) << (e < 6 ? 6 - e : 0));
    }
    static int top_bit(uint32_t v) { return v == 0 ? 0 : 31 - __builtin_clz(v); }

    // alpha(s, t): opacity of the texture, 0 to 256. Asked for when it cuts out the shape (leaves, wings).
    template <class F>
    void triangle(uint8_t* rdram, uint32_t zimage, const ClipVertex (&t)[3], float width, float height,
                  const int (&scissor)[4], uint32_t mode, bool test, bool update, Rounding rounding, F alpha) {
        const uint32_t image = (zimage - depths) / (W * H * 2);
        if (image >= 13 || zimage + W * H * 2 > 0x800000) return;
        const Outline o(t, width, height, rounding);
        int32_t x[4], y[4];
        for (int i = 0; i < o.n; i++) {
            x[i] = (int32_t)std::floor(std::clamp(o.x[i], -65536.0f, 65536.0f) * 4);
            y[i] = (int32_t)std::floor(std::clamp(o.y[i], -65536.0f, 65536.0f) * 4);
        }
        for (int k = 1; k + 1 < o.n; k++) {
            int c[3] = {0, k, k + 1};
            int64_t area = (int64_t)(x[c[1]] - x[c[0]]) * (y[c[2]] - y[c[0]]) - (int64_t)(y[c[1]] - y[c[0]]) * (x[c[2]] - x[c[0]]);
            if (area == 0) continue;
            if (area < 0) std::swap(c[1], c[2]), area = -area;
            // Depth: z = z0 + (x - x0) * across + (y - y0) * down, x and y in quarters of a pixel.
            float depth[3];
            for (int i = 0; i < 3; i++) depth[i] = (o.z[c[i]] * 0.5f + 0.5f) * 0x3FE00;
            const float dx1 = x[c[1]] - x[c[0]], dy1 = y[c[1]] - y[c[0]], dx2 = x[c[2]] - x[c[0]], dy2 = y[c[2]] - y[c[0]];
            const float across = ((depth[1] - depth[0]) * dy2 - (depth[2] - depth[0]) * dy1) / area;
            const float down = ((depth[2] - depth[0]) * dx1 - (depth[1] - depth[0]) * dx2) / area;
            const int slope = steepness(across * 0.5f) + steepness(down * 0.5f);  // per pixel, in eighths
            const int own = slope >= 0x4000 ? 15 : slope == 0 ? 0 : slope == 1 ? 1 : top_bit(slope) + 1;
            // Each side: how far inside a point is, and by how much the eight samples differ from the pixel's corner.
            struct Side { int64_t start, across, down, sample[8], nearest, farthest; } sides[3];
            for (int e = 0; e < 3; e++) {
                const int a = c[e], b = c[(e + 1) % 3];
                const int64_t ex = x[b] - x[a], ey = y[b] - y[a];
                Side& side = sides[e];
                // A point right on the side belongs to the triangle on the left and on top only.
                side.start = -ex * y[a] + ey * x[a] - !(ey < 0 || (ey == 0 && ex > 0));
                side.across = -ey * 4, side.down = ex * 4;
                for (int s = 0; s < 8; s++) side.sample[s] = ex * (s >> 1) - ey * ((s & 1) * 2 + (s >> 1 & 1));
                side.nearest = *std::min_element(side.sample, side.sample + 8), side.farthest = *std::max_element(side.sample, side.sample + 8);
            }
            const int left = std::max(scissor[0], *std::min_element(x, x + o.n) >> 2), top = std::max(scissor[1], *std::min_element(y, y + o.n) >> 2);
            const int right = std::min({scissor[2], W, (*std::max_element(x, x + o.n) >> 2) + 1});
            const int bottom = std::min({scissor[3], H, (*std::max_element(y, y + o.n) >> 2) + 1});
            for (int py = top; py < bottom; py++) for (int px = left; px < right; px++) {
                int64_t in[3];
                bool out = false, whole = true;
                for (int e = 0; e < 3; e++) {
                    in[e] = sides[e].start + sides[e].across * px + sides[e].down * py;
                    out |= in[e] + sides[e].farthest < 0, whole &= in[e] + sides[e].nearest >= 0;
                }
                if (out) continue;
                int samples = whole ? 8 : 0, sx = px * 4, sy = py * 4;  // the first sample covered gives the depth
                for (int s = 0; s < 8 && !whole; s++) {
                    if (in[0] + sides[0].sample[s] < 0 || in[1] + sides[1].sample[s] < 0 || in[2] + sides[2].sample[s] < 0) continue;
                    if (samples++ == 0) sx = px * 4 + (s & 1) * 2 + (s >> 1 & 1), sy = py * 4 + (s >> 1);
                }
                if (samples == 0 || (!(mode & SMOOTH) && (sx & 3 || sy & 3))) continue;
                if (mode & CUT_OUT) {
                    // Taken at the pixel's corner, even when the triangle does not cover it.
                    const float ax = px * 4 - x[c[0]], ay = py * 4 - y[c[0]];
                    const float k1 = (ax * dy2 - ay * dx2) / area, k2 = (ay * dx1 - ax * dy1) / area, k0 = 1 - k1 - k2;
                    auto mix = [&](const float (&v)[4]) { return k0 * v[c[0]] + k1 * v[c[1]] + k2 * v[c[2]]; };
                    const float w = 1.0f / mix(o.iw);
                    samples = (alpha(mix(o.s) * w, mix(o.t) * w) * samples + 4) >> 8;
                    if (samples == 0) continue;
                }
                const float at = depth[0] + (sx - x[c[0]]) * across + (sy - y[c[0]]) * down;
                pixel(rdram, zimage, image, py * W + px, (int32_t)std::clamp(at, 0.0f, 262143.0f), own, samples, mode, test, update);
            }
        }
    }

private:
    static int steepness(float per_pixel) {
        const int v = (int)std::floor(std::clamp(per_pixel, -32768.0f, 32767.0f));
        return v < 0 ? ~v : v;
    }
    void pixel(uint8_t* rdram, uint32_t zimage, uint32_t image, int i, int32_t z, int own, int samples, uint32_t mode, bool test, bool update) {
        uint16_t& stored = *reinterpret_cast<uint16_t*>(rdram + ((zimage + i * 2) ^ 2));
        const int before = mode & READS ? covered[i] : 7;
        const bool full = (before + samples) & 8;
        bool farther = true;
        if (test) {
            const int32_t old = unpack(stored);
            const int precision = stored >> 13;
            uint32_t slope = 1u << ((stored & 3) << 2 | slopes[image][i]);
            bool same_plane = false;
            if (precision < 3) {
                same_plane = slope == 0x8000;
                slope = same_plane ? 0xFFFF : std::max(slope << 1, 16u >> precision);
            }
            const int32_t margin = 8 << top_bit(slope | (own == 1 ? 3u : 1u << own));
            const bool nearer = same_plane || z - margin <= old, empty = old == 0x3FFFF;
            farther = same_plane || z + margin >= old;
            switch (mode & KIND) {
                case 0x800: if (z >= old && !empty) return; break;              // see-through
                case 0xC00: if (!farther || !nearer || empty) return; break;    // laid on a surface
                default: if (!empty && (full ? z >= old : !nearer)) return;
            }
        }
        const bool blended = mode & FORCED || (!full && mode & SMOOTH && farther);
        switch (mode & COVERAGE) {
            case 0x000: covered[i] = blended ? std::min(before + samples, 7) : samples - 1; break;
            case 0x100: covered[i] = (before + samples) & 7; break;
            case 0x200: covered[i] = 7;
        }
        if (update) stored = pack(z, own), slopes[image][i] = own & 3;
    }
};

// The 8x8 pixels at the centre of the screen: which triangle shows there.
struct Focus {
    static constexpr int X = 156, Y = 116;
    uint32_t shown[64] = {}, triangles = 0;
    float nearest[64] = {};  // 1/w
    uint64_t last_copy = 0;

    void clear() {
        memset(shown, 0, sizeof(shown));
        memset(nearest, 0, sizeof(nearest));
    }
    void triangle(const ClipVertex (&t)[3], bool test, bool update) {
        triangles++;
        cover(t, 320.0f, 240.0f, X, Y, X + 8, Y + 8, [&](int x, int y, float iw) {
            const int i = (y - Y) * 8 + x - X;
            if (test && iw < nearest[i]) return;
            shown[i] = triangles;
            if (update) nearest[i] = iw;
        });
    }
    // The game only compares one copy with the next: any value that differs per triangle will do.
    void copy(uint8_t* rdram, uint32_t to) const {
        if (to + 128 > 0x800000) return;
        for (int i = 0; i < 64; i++)
            *reinterpret_cast<uint16_t*>(rdram + ((to + i * 2) ^ 2)) = (uint16_t)(shown[i] * 2654435761u >> 16 | 1);
    }
};

}  // namespace snap
