// The touch screen in the game's menus. A tap brings the menu's mark (the orange corners) under the finger with
// the stick, reading where it is after each push, and only then presses A: it never confirms something else.
// Where no mark is shown, as in the talks, a tap is A. Positions are the game's, 320x240.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace snap {

// Where the mark is going (FocusMark in the decompilation).
struct Mark {
    bool shown = false;
    float x = 0, y = 0, w = 0, h = 0;
};

class Touch {
public:
    struct Input { uint16_t buttons = 0; float x = 0, y = 0; };

    void tap(float x, float y) { *this = {}; active = true, to_x = x, to_y = y; }
    void cancel() { active = false; }

    Input step(uint64_t ms, const Mark& mark) {
        if (!active) return {};
        if (ms < release) return input;
        if (ms < next) return {};
        if (input.buttons == A) return active = false, Input{};
        const bool first = pushes == 0;
        if (!mark.shown) {
            // Leaving the pictures hides the mark for a moment.
            if (!first) return ms - next > 1500 ? (active = false, Input{}) : Input{};
            return push(ms, {A});
        }
        const float margin = std::clamp(mark.h * 0.4f, 3.0f, 8.0f);
        const float dx = outside(to_x, mark.x - margin, mark.x + mark.w + margin);
        const float dy = outside(to_y, mark.y - margin, mark.y + mark.h + margin);
        const bool message = to_x > 100 && to_y > 155;  // the text at the bottom of most menus
        if ((dx == 0 && dy == 0) || (first && message)) return push(ms, {A});
        if (!first) {
            const bool moved = mark.x != from.x || mark.y != from.y;
            still = moved ? 0 : still + 1;
            // Back where it came from: the finger is between two choices. Six pushes without effect: out of reach.
            if (pushes > 40 || still >= 6 || (moved && ((input.x * dx < 0 && dy == 0) || (input.y * dy > 0 && dx == 0)))) return active = false, Input{};
        }
        from = mark;
        if (first && to_x < 90 && mark.x >= 100) return push(ms, {B}, 600);  // from the pictures to the tabs
        const bool sideways = dy == 0 || (dx != 0 && still / 2 % 2 == 0);
        return push(ms, sideways ? Input{0, dx > 0 ? 1.0f : -1.0f, 0} : Input{0, 0, dy > 0 ? -1.0f : 1.0f});
    }

private:
    static constexpr uint16_t A = 0x8000, B = 0x4000;
    static float outside(float v, float low, float high) { return v < low ? v - low : v > high ? v - high : 0; }
    Input push(uint64_t ms, Input i, unsigned rest = 80) {
        pushes++;
        release = ms + 80, next = release + rest;
        return input = i;
    }

    bool active = false;
    float to_x = 0, to_y = 0;
    Input input;
    uint64_t release = 0, next = 0;
    int pushes = 0, still = 0;
    Mark from;
};

}  // namespace snap
