// Taps on two menus laid out as the game's: the photos to choose, with their tabs, and the letters of the name.
#include <cstdio>
#include "touch.hpp"

struct Menu {
    bool letters = false, tabs = false, shown = true;
    int column = 0, row = 0, tab = 0, chosen = -1, a = 0, last = 0;
    snap::Mark mark() const {
        if (letters) return {shown, column * 13 + 25.0f, row * 10 + 22.0f, 4, 5};
        if (tabs) return {shown, 21, (tab == 0 ? 0 : tab + 5) * 24 + 29.0f, 62, 13};
        return {shown, column * 66 + 107.0f, row * 55 + 56.0f, 51, 38};
    }
    void play(const snap::Touch::Input& i) {
        const int now = i.buttons | (i.x > 0) | (i.x < 0) << 1 | (i.y > 0) << 2 | (i.y < 0) << 3;
        const int pressed = now & ~last;
        last = now;
        if (pressed & 0x8000) a++, chosen = tabs ? 100 + tab : row * 10 + column;
        if (pressed & 0x4000) tabs = true;
        const int columns = letters ? 5 : 3, rows = letters ? 19 : 2;
        if (tabs) tab = std::clamp(tab + (pressed >> 3 & 1) - (pressed >> 2 & 1), 0, 2);
        else column = std::clamp(column + (pressed & 1) - (pressed >> 1 & 1), 0, columns - 1),
             row = std::clamp(row + (pressed >> 3 & 1) - (pressed >> 2 & 1), 0, rows - 1);
    }
};

static int failures;
static void expect(const char* what, Menu menu, float x, float y, int chosen) {
    snap::Touch touch;
    touch.tap(x, y);
    for (uint64_t ms = 1000; ms < 12000; ms += 20) menu.play(touch.step(ms, menu.mark()));
    if (menu.chosen != chosen || menu.a != (chosen >= 0)) failures++, printf("[check] touch, %s: %d chosen %d times, expected %d\n", what, menu.chosen, menu.a, chosen);
}

int main() {
    for (int start = 0; start < 6; start++)
        for (int to = 0; to < 6; to++) {
            Menu m;
            m.column = start % 3, m.row = start / 3;
            expect("a photo", m, 107 + to % 3 * 66 + 25, 56 + to / 3 * 55 + 19, to / 3 * 10 + to % 3);
        }
    for (int row = 0; row < 19; row++)
        for (int column = 0; column < 5; column++) {
            Menu m;
            m.letters = true, m.column = 2, m.row = 9;
            expect("a letter", m, column * 13 + 27, row * 10 + 24.5f, row * 10 + column);
        }
    Menu m;
    expect("a tab from the photos", m, 52, 203, 102);
    expect("the message", m, 200, 190, 0);
    expect("nothing", m, 5, 100, -1);
    expect("above the photos", m, 200, 20, -1);
    m.tabs = true;
    expect("a tab", m, 52, 179, 101);
    expect("a photo from the tabs", m, 132, 75, -1);
    expect("between two tabs", m, 52, 100, -1);
    m.shown = false;
    expect("a talk", m, 52, 100, 100);
    printf("[check] touch: %d failures\n", failures);
    return failures != 0;
}
