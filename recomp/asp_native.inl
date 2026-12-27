// NEON versions of the busiest commands of the game's audio microcode, inserted in the recompiled
// aspMain by tools/generate.sh. Same principle as aspmain_native.inl of GSBall (GPL-3.0), for the
// microcode Snap uses (libultra's aspMain). Each command leaves the same DMEM and RDRAM as the
// microcode; what is not covered returns false and runs recompiled.
// Defining SNAP_ASP_CHECK runs both and compares them; snap_asp_report() then gives the result.
// DMEM holds host-endian 32-bit words: vrev32 puts its halfwords in order.
#include <arm_neon.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#ifdef SNAP_ASP_CHECK
#include "snap_game.h"
#endif

namespace snap_asp {

// DMEM addresses. Buffers are set by SETBUFF; STATE receives a voice's saved state.
constexpr uint32_t IN = 0x360, OUT = 0x362, COUNT = 0x364, AUX = 0x36A, ENVELOPE = 0x370;
constexpr uint32_t BUFFERS = 0x5C0, BOOK = 0x4C0, FILTERS = 0xC0, STATE = 0xF90;

inline int16_t& s16(uint32_t a) { return *reinterpret_cast<int16_t*>(dmem + ((a & 0xFFE) ^ 2)); }
inline uint16_t u16(uint32_t a) { return s16(a); }
inline uint32_t& word(uint32_t a) { return *reinterpret_cast<uint32_t*>(dmem + (a & 0xFFC)); }
inline int16x8_t get(uint32_t a) { return vrev32q_s16(vld1q_s16(reinterpret_cast<int16_t*>(dmem + a))); }
inline void put(uint32_t a, int16x8_t v) { vst1q_s16(reinterpret_cast<int16_t*>(dmem + a), vrev32q_s16(v)); }

inline uint32_t address(uint32_t c1) { return (c1 & 0xFFFFFF) + word(0x320 + (c1 >> 24) * 4); }

// A vector-aligned buffer between the first one and the saved state.
inline bool buffer(uint32_t a, uint32_t size) { return (a & 15) == 0 && a >= BUFFERS && a + size <= STATE; }
inline bool apart(uint32_t a, uint32_t b, uint32_t size) { return a + size <= b || b + size <= a; }

// clamp((out * 0x7FFF * 2 + in * gain * 2 + 0x8000) >> 16)
inline int16x8_t mix(int16x8_t out, int16x8_t in, int16x8_t gain) {
    const int16x4_t one = vdup_n_s16(0x7FFF);
    return vcombine_s16(
        vqrshrn_n_s32(vmlal_s16(vmull_s16(vget_low_s16(out), one), vget_low_s16(in), vget_low_s16(gain)), 15),
        vqrshrn_n_s32(vmlal_s16(vmull_s16(vget_high_s16(out), one), vget_high_s16(in), vget_high_s16(gain)), 15));
}

inline bool clear(uint32_t c0, uint32_t c1) {
    const uint32_t size = ((c1 & 0xFFFF) + 15) & ~15u, a = (c0 & 0xFFFF) + BUFFERS;
    if (!buffer(a, size)) return false;
    memset(dmem + a, 0, size);
    return true;
}

inline bool move(uint32_t c0, uint32_t c1) {
    const uint32_t size = ((c1 & 0xFFFF) + 15) & ~15u;
    const uint32_t in = (c0 & 0xFFFF) + BUFFERS, out = (c1 >> 16) + BUFFERS;
    if (!buffer(in, size) || !buffer(out, size)) return false;
    for (uint32_t i = 0; i < size; i += 16) put(out + i, get(in + i));
    return true;
}

inline bool interleave(uint32_t c1) {
    const uint32_t size = (u16(COUNT) + 15) & ~15u, out = u16(OUT);
    const uint32_t left = (c1 >> 16) + BUFFERS, right = (c1 & 0xFFFF) + BUFFERS;
    if (!buffer(left, size) || !buffer(right, size) || !buffer(out, size * 2)) return false;
    for (uint32_t i = 0; i < size; i += 16) {
        const int16x8x2_t pair = vzipq_s16(get(left + i), get(right + i));
        put(out + i * 2, pair.val[0]);
        put(out + i * 2 + 16, pair.val[1]);
    }
    return true;
}

inline bool mixer(uint32_t c0, uint32_t c1) {
    const uint32_t size = (u16(COUNT) + 31) & ~31u;
    const uint32_t in = (c1 >> 16) + BUFFERS, out = (c1 & 0xFFFF) + BUFFERS;
    if (!buffer(in, size) || !buffer(out, size) || (in != out && !apart(in, out, size))) return false;
    const int16x8_t gain = vdupq_n_s16(static_cast<int16_t>(c0));
    for (uint32_t i = 0; i < size; i += 16) put(out + i, mix(get(out + i), get(in + i), gain));
    return true;
}

// Big-endian word at any byte address.
inline uint32_t bytes(uint32_t a) {
    const uint32_t shift = (a & 3) * 8;
    return shift == 0 ? word(a) : word(a) << shift | word(a + 4) >> (32 - shift);
}

// Eight samples from their residuals, the predictor's two rows and the two samples before them.
inline int16x8_t predict(int16x8_t residual, const int16x8_t* rows, int16_t before2, int16_t before1) {
    const int16x4_t r0 = vget_low_s16(residual), r1 = vget_high_s16(residual);
    int32x4_t lo = vmull_n_s16(vget_low_s16(rows[0]), before2), hi = vmull_n_s16(vget_high_s16(rows[0]), before2);
    lo = vmlal_n_s16(lo, vget_low_s16(rows[1]), before1);
    hi = vmlal_n_s16(hi, vget_high_s16(rows[1]), before1);
    lo = vmlal_n_s16(lo, r0, 1 << 11);
    hi = vmlal_n_s16(hi, r1, 1 << 11);
    lo = vmlal_lane_s16(lo, vget_low_s16(rows[2]), r0, 0);
    hi = vmlal_lane_s16(hi, vget_high_s16(rows[2]), r0, 0);
    lo = vmlal_lane_s16(lo, vget_low_s16(rows[3]), r0, 1);
    hi = vmlal_lane_s16(hi, vget_high_s16(rows[3]), r0, 1);
    lo = vmlal_lane_s16(lo, vget_low_s16(rows[4]), r0, 2);
    hi = vmlal_lane_s16(hi, vget_high_s16(rows[4]), r0, 2);
    hi = vmlal_lane_s16(hi, vget_high_s16(rows[5]), r0, 3);
    hi = vmlal_lane_s16(hi, vget_high_s16(rows[6]), r1, 0);
    hi = vmlal_lane_s16(hi, vget_high_s16(rows[7]), r1, 1);
    hi = vmlal_lane_s16(hi, vget_high_s16(rows[8]), r1, 2);
    return vcombine_s16(vqshrn_n_s32(lo, 11), vqshrn_n_s32(hi, 11));
}

inline bool adpcm(uint8_t* rdram, uint32_t c0, uint32_t c1) {
    const uint32_t flags = c0 >> 16, state = address(c1);
    uint32_t in = u16(IN), out = u16(OUT);
    const uint32_t frames = (u16(COUNT) + 31) / 32;
    if (!buffer(out, 32 + frames * 32) || in + frames * 9 + 16 > 0x1000) return false;
    if (flags & 1) memset(dmem + out, 0, 32);
    else dma_rdram_to_dmem(rdram, out, flags & 2 ? word(ENVELOPE) : state, 0x1F);
    int16x8_t last = get(out + 16);
    out += 32;
    uint32_t header = dmem[in ^ 3], first = bytes(in + 1), second = bytes(in + 5);
    for (uint32_t i = 0; i < frames; i++, out += 32) {
        const uint8x8_t packed = vrev32_u8(vcreate_u8(static_cast<uint64_t>(second) << 32 | first));
        const int16x8_t wide = vreinterpretq_s16_u16(vmovl_u8(packed));
        const int scale = header >> 4;
        const int16x8_t shift = vdupq_n_s16(scale < 12 ? scale - 12 : 0);
        const int16x8x2_t residual = vzipq_s16(
            vshlq_s16(vandq_s16(vshlq_n_s16(wide, 8), vdupq_n_s16(-0x1000)), shift),
            vshlq_s16(vshlq_n_s16(wide, 12), shift));
        // The second row again, one more sample later each time.
        const uint32_t entry = BOOK + (header & 15) * 32;
        const int16x8_t zero = vdupq_n_s16(0), book = get(entry + 16);
        const int16x8_t rows[] = {get(entry), book, vextq_s16(zero, book, 7), vextq_s16(zero, book, 6),
                                  vextq_s16(zero, book, 5), vextq_s16(zero, book, 4), vextq_s16(zero, book, 3),
                                  vextq_s16(zero, book, 2), vextq_s16(zero, book, 1)};
        // The microcode reads the next frame before it writes this one: the buffers may meet.
        in += 9;
        header = dmem[in ^ 3], first = bytes(in + 1), second = bytes(in + 5);
        const int16x8_t half = predict(residual.val[0], rows, vgetq_lane_s16(last, 6), vgetq_lane_s16(last, 7));
        last = predict(residual.val[1], rows, vgetq_lane_s16(half, 6), vgetq_lane_s16(half, 7));
        put(out, half);
        put(out + 16, last);
    }
    dma_dmem_to_rdram(rdram, out - 32, state, 0x1F);
    return true;
}

// One sample's four products with its filter.
inline int16x4_t taps(const int16_t* samples, uint32_t fraction) {
    const int16_t* filter = reinterpret_cast<int16_t*>(dmem + FILTERS + (fraction >> 10) * 8);
    return vqrdmulh_s16(vld1_s16(samples), vrev32_s16(vld1_s16(filter)));
}

inline bool resample(uint8_t* rdram, uint32_t c0, uint32_t c1) {
    const uint32_t flags = c0 >> 16, state = address(c1), step = (c0 & 0xFFFF) * 2;
    const uint32_t start = u16(IN), groups = std::max((s16(COUNT) + 15) / 16, 1);
    uint32_t in = start, out = u16(OUT);
    // 0x30: what one group reads at most, and what the end saves.
    const uint32_t length = ((static_cast<uint64_t>(step) * 8 * groups) >> 16) * 2 + 0x30;
    if ((in & 1) || in < BOOK + 0x20 || in + length > STATE || !buffer(out, groups * 16)) return false;
    if (flags & 1) {
        memset(dmem + STATE, 0, 8);
        s16(STATE + 8) = 0;
    } else {
        dma_rdram_to_dmem(rdram, STATE, state, 0x1F);
    }
    if (flags & 2) {
        if (u16(STATE + 10) > 15 || (u16(STATE + 10) & 1)) return false;
        for (int i = 0; i < 8; i++) s16(in - 16 + 2 * i) = s16(STATE + 16 + 2 * i);
        in -= u16(STATE + 10);
    }
    in -= 8;
    for (int i = 0; i < 4; i++) s16(in + 2 * i) = s16(STATE + 2 * i);
    uint32_t at = u16(STATE + 8);  // position after `in`, 16.16
    for (uint32_t g = 0; g < groups; g++, out += 16) {
        // Everything the group reads, in order, before it writes.
        const uint32_t base = (in + (at >> 16) * 2) & ~3u;
        int16_t samples[24];
        for (int i = 0; i < 3; i++) vst1q_s16(samples + 8 * i, get(base + 16 * i));
        const int16_t* from = samples + static_cast<int32_t>(in - base) / 2;
        int16x4_t sums[2];
        for (int half = 0; half < 2; half++) {
            int16x4_t t[4];
            for (int k = 0; k < 4; k++, at += step) t[k] = taps(from + (at >> 16), at & 0xFFFF);
            const int16x4x2_t ab = vtrn_s16(t[0], t[1]), cd = vtrn_s16(t[2], t[3]);
            const int32x2x2_t pairs = vtrn_s32(vreinterpret_s32_s16(vqadd_s16(ab.val[0], ab.val[1])),
                                               vreinterpret_s32_s16(vqadd_s16(cd.val[0], cd.val[1])));
            sums[half] = vqadd_s16(vreinterpret_s16_s32(pairs.val[0]), vreinterpret_s16_s32(pairs.val[1]));
        }
        put(out, vcombine_s16(sums[0], sums[1]));
    }
    in += (at >> 16) * 2;
    s16(STATE + 8) = static_cast<int16_t>(at);
    for (int i = 0; i < 4; i++) s16(STATE + 2 * i) = s16(in + 2 * i);
    in += 8;
    const uint32_t excess = (in - start) & 15;
    s16(STATE + 10) = excess == 0 ? 0 : 16 - excess;
    for (int i = 0; i < 8; i++) s16(STATE + 16 + 2 * i) = s16(in - excess + 2 * i);
    dma_dmem_to_rdram(rdram, STATE, state, 0x1F);
    return true;
}

inline int32_t saturate(int64_t v) { return v > INT32_MAX ? INT32_MAX : v < INT32_MIN ? INT32_MIN : static_cast<int32_t>(v); }

// The volume of one side: eight 16.16 values, multiplied by `rate` at each step until `target`.
struct Ramp {
    int32x4_t lo, hi;
    int32_t rate;
    int16_t target;

    // The first eight values go straight from `volume` to volume * rate.
    void begin(int16_t volume) {
        const int32_t goal = saturate(static_cast<int64_t>(volume) * rate);
        const int32_t delta = std::clamp((goal >> 16) - volume, -32768, 32767);
        int32_t v[8];
        for (int k = 0; k < 8; k++) {
            const int64_t part = u16(0xB0 + 2 * k);  // (k + 1) / 8
            v[k] = saturate(((part * (goal & 0xFFFF)) >> 16) + part * delta + static_cast<int64_t>(volume) * 65536);
        }
        lo = vld1q_s32(v), hi = vld1q_s32(v + 4);
    }
    void step() {
        auto times = [this](int32x4_t v) {
            return vcombine_s32(vqshrn_n_s64(vmull_n_s32(vget_low_s32(v), rate), 16),
                                vqshrn_n_s64(vmull_n_s32(vget_high_s32(v), rate), 16));
        };
        lo = times(lo), hi = times(hi);
    }
    // Stops at the target, which only replaces the integer part.
    int16x8_t limit() {
        int16x8_t v = vcombine_s16(vshrn_n_s32(lo, 16), vshrn_n_s32(hi, 16));
        v = (rate >> 16) > 0 ? vreinterpretq_s16_u16(vminq_u16(vreinterpretq_u16_s16(v), vdupq_n_u16(target)))
                             : vmaxq_s16(v, vdupq_n_s16(target));
        const uint32x4_t low = vdupq_n_u32(0xFFFF);
        lo = vbslq_s32(low, lo, vshll_n_s16(vget_low_s16(v), 16));
        hi = vbslq_s32(low, hi, vshll_n_s16(vget_high_s16(v), 16));
        return v;
    }
    void load(uint32_t a) {
        const int16x8_t v = get(a), f = get(a + 16);
        const int16x8x2_t w = vzipq_s16(f, v);
        lo = vreinterpretq_s32_s16(w.val[0]), hi = vreinterpretq_s32_s16(w.val[1]);
    }
    void save(uint32_t a) const {
        const int16x8x2_t w = vuzpq_s16(vreinterpretq_s16_s32(lo), vreinterpretq_s16_s32(hi));
        put(a, w.val[1]);
        put(a + 16, w.val[0]);
    }
};

inline bool envmixer(uint8_t* rdram, uint32_t c0, uint32_t c1) {
    const uint32_t flags = c0 >> 16, state = address(c1);
    const bool aux = flags & 8, init = flags & 1;
    // The microcode mixes at least one block, or two after a start.
    const uint32_t blocks = std::max((s16(COUNT) + 15) / 16, init ? 2 : 1), size = blocks * 16;
    const uint32_t all[] = {u16(IN), u16(OUT), u16(AUX), u16(AUX + 2), u16(AUX + 4)};
    const int used = aux ? 5 : 3;
    for (int i = 0; i < used; i++) {
        if (!buffer(all[i], size)) return false;
        for (int j = 0; j < i; j++) if (!apart(all[i], all[j], size)) return false;
    }
    if (init) put(STATE + 0x40, get(ENVELOPE));
    else dma_rdram_to_dmem(rdram, STATE, state, 0x4F);
    const uint32_t e = STATE + 0x40;  // target, rate (32 bits) for each side, then dry and wet levels
    Ramp side[2];
    for (int i = 0; i < 2; i++) {
        side[i].target = s16(e + 6 * i);
        side[i].rate = static_cast<int32_t>(static_cast<uint32_t>(u16(e + 6 * i + 2)) << 16 | u16(e + 6 * i + 4));
        if (init) side[i].begin(s16(0x366 + 2 * i));
        else side[i].load(STATE + 0x20 * i);
    }
    const int16x8_t dry = vdupq_n_s16(s16(e + 12)), wet = vdupq_n_s16(s16(e + 14));
    for (uint32_t b = 0; b < size; b += 16) {
        const int16x8_t in = get(all[0] + b);
        for (int i = 0; i < 2; i++) {
            if (b != 0 || !init) side[i].step();
            const int16x8_t volume = side[i].limit();
            put(all[1 + i] + b, mix(get(all[1 + i] + b), in, vqrdmulhq_s16(volume, dry)));
            if (aux) put(all[3 + i] + b, mix(get(all[3 + i] + b), in, vqrdmulhq_s16(volume, wet)));
        }
    }
    for (int i = 0; i < 2; i++) side[i].save(STATE + 0x20 * i);
    dma_dmem_to_rdram(rdram, STATE, state, 0x4F);
    return true;
}

inline bool command(uint8_t* rdram, uint32_t c0, uint32_t c1) {
    switch (c0 >> 24) {
        case 0x01: return adpcm(rdram, c0 & 0xFFFFFF, c1);
        case 0x02: return clear(c0, c1);
        case 0x03: return envmixer(rdram, c0 & 0xFFFFFF, c1);
        case 0x05: return resample(rdram, c0 & 0xFFFFFF, c1);
        case 0x0A: return move(c0, c1);
        case 0x0C: return mixer(c0, c1);
        case 0x0D: return interleave(c1);
        default: return false;
    }
}

#ifdef SNAP_ASP_CHECK
// Runs the command here, undoes it, lets the microcode do it, and compares at the next command.
struct Check {
    uint8_t mine[0x1000], before[0x1000], state[0x50], old_state[0x50], loop[0x20];
    uint32_t c0, c1, saved, saved_size, task, looped;
    bool pending;
    unsigned done[16], left[16], wrong[16];
};
inline Check check;

inline void compare(uint8_t* rdram) {
    if (!check.pending) return;
    check.pending = false;
    if (check.task != snap::audio_tasks) return;  // last command of its list: DMEM is gone
    // The game prepares its next list meanwhile and gives the voice a new sound: each read its own loop.
    // shortcut: the voice then plays one block from the wrong loop, on the Vita too. Copy the loops with the list if it is ever heard.
    if (check.looped != 0 && memcmp(check.loop, rdram + check.looped, sizeof check.loop) != 0) return;
    // Left out: the command list, and scratch space no command reads again.
    bool same = memcmp(check.mine, dmem, 0x380) == 0 && memcmp(check.mine + BOOK, dmem + BOOK, STATE - BOOK) == 0;
    same &= memcmp(check.state, rdram + check.saved, check.saved_size) == 0;
    if (!same && check.wrong[check.c0 >> 24]++ < 3) {
        uint32_t a = 0;
        while (a < STATE && (check.mine[a] == dmem[a] || (a >= 0x380 && a < BOOK))) a++;
        auto at = [&](const uint8_t* m) { return *reinterpret_cast<const int16_t*>(m + (a & 0xFFE)); };
        fprintf(stderr, "[audio] command %08X %08X differs, first at DMEM %03X: was %d, here %d, microcode %d, buffers %04X %04X %04X\n",
                check.c0, check.c1, a, at(check.before), at(check.mine), at(dmem), u16(IN), u16(OUT), u16(COUNT));
        // What it started from, for a test of its own.
        if (FILE* f = fopen(("/out/asp-" + std::to_string(check.c0 >> 24) + "-" + std::to_string(check.wrong[check.c0 >> 24]) + ".bin").c_str(), "wb")) {
            fwrite(&check.c0, 4, 2, f);
            fwrite(check.old_state, 1, sizeof check.old_state, f);
            for (const uint8_t* m : {check.before, check.mine, dmem}) fwrite(m, 1, 0x1000, f);
            fclose(f);
        }
    }
}

inline bool run(uint8_t* rdram, uint32_t c0, uint32_t c1) {
    compare(rdram);
    const uint32_t op = c0 >> 24;
    if (op > 15) return false;
    // No more than what the command saves: the game may be changing the memory around it.
    check.saved_size = op == 3 ? 0x50 : op == 1 || op == 5 ? 0x20 : 0;
    check.saved = check.saved_size != 0 ? address(c1) & 0x7FFFF8 : 0;
    check.looped = op == 1 && (c0 >> 16 & 2) ? word(ENVELOPE) & 0x7FFFF8 : 0;
    memcpy(check.loop, rdram + check.looped, sizeof check.loop);
    check.task = snap::audio_tasks;
    memcpy(check.before, dmem, 0x1000);
    memcpy(check.old_state, rdram + check.saved, check.saved_size);
    const bool done = command(rdram, c0, c1);
    (done ? check.done : check.left)[op]++;
    memcpy(check.mine, dmem, 0x1000);
    memcpy(dmem, check.before, 0x1000);
    memcpy(check.state, rdram + check.saved, check.saved_size);
    memcpy(rdram + check.saved, check.old_state, check.saved_size);
    check.c0 = c0, check.c1 = c1, check.pending = done;
    return false;
}
#else
inline bool run(uint8_t* rdram, uint32_t c0, uint32_t c1) { return command(rdram, c0, c1); }
#endif

}  // namespace snap_asp

#ifdef SNAP_ASP_CHECK
// False when a native command differed from the microcode, or none ran.
bool snap_asp_report() {
    unsigned done = 0, wrong = 0;
    for (int op = 0; op < 16; op++) {
        const auto& c = snap_asp::check;
        done += c.done[op], wrong += c.wrong[op];
        if (c.done[op] + c.left[op] != 0)
            fprintf(stderr, "[audio] command %02X: %u native, %u left, %u wrong\n", op, c.done[op], c.left[op], c.wrong[op]);
    }
    return done != 0 && wrong == 0;
}
#endif
