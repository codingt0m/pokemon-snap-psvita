// Sound on its way from the game to the speakers, in frames of two samples at the game's own rate.
// The game delivers on its threads, the host plays from one of its own.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <mutex>

namespace snap {

struct Sound {
    static constexpr size_t SIZE = 16384;   // half a second at 32 kHz
    // Kept in hand against a late delivery, 80 ms. The game is told only about what comes on top, so it
    // makes a little more until this much is there, as it does when a real N64 runs low.
    static constexpr size_t RESERVE = 2560;

    std::mutex mutex;
    int16_t ring[SIZE][2];
    size_t first = 0, count = 0;
    bool playing = false;
    unsigned gaps = 0, lost = 0;  // times it ran dry, frames that did not fit

    void push(const int16_t* samples, size_t n) {
        std::lock_guard lock(mutex);
        // The game never makes less than its clock asks for. When the speakers' clock is slower, one
        // frame left out of each delivery (1 in 640) keeps the delay from growing, too little to hear.
        if (count > 2 * RESERVE && n >= 2) samples += 2, n -= 2;
        for (size_t i = 0; i + 1 < n; i += 2) {
            if (count == SIZE) { lost++; continue; }
            int16_t* to = ring[(first + count++) % SIZE];
            to[0] = samples[i + 1], to[1] = samples[i];  // the two halves of a word are swapped in memory
        }
    }
    // Silence until the reserve is there, at the start and after running dry: one gap, not many.
    void pull(int16_t* out, size_t frames) {
        std::lock_guard lock(mutex);
        if (!playing && count >= RESERVE) playing = true;
        const size_t n = playing ? std::min(count, frames) : 0;
        for (size_t i = 0; i < n; i++) memcpy(out + i * 2, ring[(first + i) % SIZE], 4);
        memset(out + n * 2, 0, (frames - n) * 4);
        first = (first + n) % SIZE, count -= n;
        if (playing && n < frames) playing = false, gaps++;
    }
    size_t remaining() {
        std::lock_guard lock(mutex);
        return count > RESERVE ? count - RESERVE : 0;
    }
};

}  // namespace snap
