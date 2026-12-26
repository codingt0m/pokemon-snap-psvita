// Pokemon Snap on N64ModernRuntime: everything that does not depend on the machine it runs on.
#ifndef SNAP_GAME_H
#define SNAP_GAME_H
#include <atomic>
#include <filesystem>
#include <vector>

#include "librecomp/game.hpp"
#include "sound.hpp"

namespace snap {
extern std::atomic<unsigned> overlay_loads, audio_tasks;
extern std::atomic<int> scene;  // which part of the game runs (enum SceneIds in the decompilation), -1 before the first
extern uint32_t (*change_scene)(uint8_t* rdram, uint32_t scene);  // for the tests: returns the scene to run instead
extern std::atomic<unsigned> openings;  // how often the opening and title were loaded
extern std::atomic<bool> in_course;  // a ride, or its demo
extern std::atomic<float> look_x, look_y;  // free look during a ride, -1 to 1, right and up (French version)
// Aiming by turning the console: how far it turned since the view last followed, in radians, right and up.
extern std::atomic<float> turn_x, turn_y;
extern std::atomic<int> gyro;  // 0: off, 1: while zoomed in, 2: always
bool paused();  // the ride's pause menu
bool credits();
bool in_options();  // the title's options (French version)

// The photo a menu shows now, three bytes per pixel, first row on top. Empty if there is none.
struct Picture { int width = 0, height = 0; std::vector<uint8_t> rgb; };
Picture shown_photo();
extern Sound sound;  // filled by the game, emptied by the host

// Achievements obtained, one bit each: see achievements.hpp. Kept in data_dir/achievements.txt, apart from the game's saves.
extern std::atomic<uint64_t> achievements_got;
extern std::atomic<uint32_t> photos_judged;
extern std::atomic<uint32_t> menu_photo;  // image of the photo a menu is drawing, for the tests

// The touch screen, in the menus only: see touch.hpp. tap takes the screen's pixels; touch_input adds what
// follows to the controller, and gives up when the player uses it. Both from the function that reads the controller.
void tap(float x, float y);
void touch_input(uint16_t* buttons, float* x, float* y);

// A word of the game's memory, 0 before its first overlay.
uint32_t peek(uint32_t address);

// Registers the game and loads its ROM. The runtime keeps its saves in data_dir.
recomp::RomValidationError load(const std::filesystem::path& data_dir, const std::filesystem::path& rom);

// Runs the game until ultramodern::quit. The caller provides the renderer, sound and input.
void run(recomp::Configuration& config);
}  // namespace snap
#endif
