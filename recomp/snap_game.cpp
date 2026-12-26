// Structure follows GSBall's host (GPL-3.0) and psnap-3ds's Snap glue (MIT).
#include "snap_game.h"
#include "gl_renderer.h"
#include "achievements.hpp"
#include "fine_photos.hpp"
#include "touch.hpp"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <mutex>

#include "librecomp/overlays.hpp"
#include "librecomp/rsp.hpp"
#include "ultramodern/ultramodern.hpp"

#define ARRLEN(x) (sizeof(x) / sizeof((x)[0]))
#include "recomp_overlays.inl"

#ifdef SNAP_FR
static constexpr uint64_t ROM_HASH = 0x6C29DFCE1A69CB29;  // XXH3-64
static constexpr uint32_t COURSE_ROM = 0x4EFCB0, TITLE_ROM = 0xA02AD0;  // overlays
#else
static constexpr uint64_t ROM_HASH = 0x73CBBC5C7DE9425C;
static constexpr uint32_t COURSE_ROM = 0x4F0610, TITLE_ROM = 0xA08E30;
#endif

gpr get_entrypoint_address();
RspUcodeFunc aspMain;

std::atomic<unsigned> snap::overlay_loads, snap::audio_tasks, snap::openings;
std::atomic<bool> snap::in_course;
std::atomic<int> snap::scene{-1};
uint32_t (*snap::change_scene)(uint8_t*, uint32_t);
static std::atomic<bool> at_title;  // the title's code is loaded
static int32_t title_end;
std::atomic<float> snap::look_x, snap::look_y, snap::turn_x, snap::turn_y;
std::atomic<int> snap::gyro{1};
extern "C" bool psr_ai_play_now;  // the runtime's audio.cpp
snap::Sound snap::sound;
static std::atomic<uint8_t*> memory;

uint32_t snap::peek(uint32_t address) {
    const uint8_t* m = memory;
    return m != nullptr ? *reinterpret_cast<const uint32_t*>(m + (address & 0x7FFFFC)) : 0;
}

// The rectangle drawn in the last buffer given to renInitCameraEx, in pixels. Only the menus' photo
// viewer calls it. Where the numbers are: photo_export.cpp of Snap64Recomp (GPL-3.0).
static struct { std::mutex lock; uint32_t buffer = 0; int stride = 0, x0 = 0, y0 = 0, x1 = 0, y1 = 0; } photo;

std::atomic<uint32_t> snap::menu_photo;
extern "C" void snap_on_photo(uint8_t* rdram, recomp_context* ctx) {
    const int width = MEM_W(0x10, ctx->r29), height = MEM_W(0x14, ctx->r29);
    auto edge = [&](int at, int side) { return MEM_H(at + 8, ctx->r5) / 4 + side * (MEM_H(at, ctx->r5) / 4); };
    std::lock_guard lock(photo.lock);
    snap::menu_photo = photo.buffer = (uint32_t)ctx->r7 & 0x7FFFFE;
    photo.stride = width;
    photo.x0 = std::max(edge(8, -1), 0), photo.x1 = std::min(edge(8, 1), width);
    photo.y0 = std::max(edge(10, -1), 0), photo.y1 = std::min(edge(10, 1), height);
    if (width <= 0 || width > 320 || height <= 0 || height > 240 || photo.buffer + width * height * 2 > 0x800000) photo.buffer = 0;
}

// 48 pixels are what a 16:9 display adds to each side. The renderer reads what comes out left of 0 as negative.
extern "C" void snap_on_sprite_limits(recomp_context* ctx) {
    if (!snap::in_course && (int32_t)ctx->r4 <= 0 && (int32_t)ctx->r5 >= 319) ctx->r4 = -48, ctx->r5 = 368;
}

// The picture described in v0 is about to be halved into the sprite kept in the stack: bitmaps of 16 bytes each.
extern "C" void snap_on_photo_halved(uint8_t* rdram, recomp_context* ctx) {
    const gpr picture = ctx->r2, sprite = MEM_W(0x44, ctx->r29);
    const int stride = MEM_W(4, picture), width = MEM_H(4, sprite), height = MEM_H(6, sprite);
    gpr bitmap = MEM_W(0x34, sprite);
    for (int y = 0, rows; y < height && (rows = MEM_H(0x0C, bitmap)) > 0; y += rows, bitmap += 16)
        snap::fine_photos.add(rdram, MEM_W(0, picture) + y * stride * 4, stride, MEM_W(8, bitmap), width, std::min(rows, height - y));
}

snap::Picture snap::shown_photo() {
    std::lock_guard lock(photo.lock);
    const uint8_t* m = memory;
    Picture p;
    // Smaller ones are thumbnails (104 wide), drawn in turn in the same buffer.
    if (m == nullptr || photo.buffer == 0 || photo.x1 - photo.x0 < 160) return p;
    p.width = photo.x1 - photo.x0, p.height = photo.y1 - photo.y0;
    for (int y = photo.y0; y < photo.y1; y++)
        for (int x = photo.x0; x < photo.x1; x++) {
            const uint16_t c = *reinterpret_cast<const uint16_t*>(m + ((photo.buffer + (y * photo.stride + x) * 2) ^ 2));
            for (int shift : {11, 6, 1}) p.rgb.push_back((c >> shift & 31) * 255 / 31);
        }
    return p;
}

std::atomic<uint64_t> snap::achievements_got;
std::atomic<uint32_t> snap::photos_judged;
static std::filesystem::path achievements_file;

static void award(uint64_t bits) {
    const uint64_t added = bits & ~snap::achievements_got.fetch_or(bits);
    if (added == 0) return;
    FILE* f = fopen(achievements_file.string().c_str(), "a");
    if (f == nullptr) fprintf(stderr, "[error] achievements not saved\n");
    for (int n = 0; n < snap::achievements::COUNT; n++) {
        if (!(added >> n & 1)) continue;
        fprintf(stderr, "[achievement] %d\n", n);
        if (f != nullptr) fprintf(f, "%d\n", n);
    }
    if (f != nullptr) fclose(f);
}

static void load_achievements() {
    FILE* f = fopen(achievements_file.string().c_str(), "r");
    if (f == nullptr) return;
    for (int n; fscanf(f, "%d", &n) == 1;) if (n >= 0 && n < snap::achievements::COUNT) snap::achievements_got |= snap::achievements::bit(n);
    fclose(f);
}

#ifdef SNAP_FR
constexpr uint32_t SAVE_POINTER = 0x800C24F0, CHALLENGE_GOALS = 0x803A6650;  // the second while a menu runs
static uint32_t saved_word(uint32_t at) {
    const uint32_t save = snap::peek(SAVE_POINTER);
    return save >= 0x80000000 && save < 0x807E0000 ? snap::peek(save + at) : 0;
}

extern "C" void snap_on_photo_judged(uint8_t* rdram, recomp_context* ctx) {
    const gpr photo = MEM_W(0x2C, ctx->r29), picture = MEM_W(0, photo);  // Photo and PhotoData in the decompilation
    const snap::achievements::Photo p{MEM_W(0, picture) >> 25, MEM_H(0x0A, photo), MEM_H(0x0C, photo), MEM_H(0x10, photo), MEM_H(0x18, photo), MEM_W(4, photo)};
    fprintf(stderr, "[judged] course %d pokemon %d special %d pose %d same %d total %d\n", p.course, p.pokemon, p.special, p.pose, p.same_pokemon, (int)p.total);
    award(snap::achievements::from_photo(p));
    snap::photos_judged++;
    // Records from before the achievements existed.
    for (int i = 0; i < 7; i++) award(snap::achievements::from_challenge(i, saved_word(0x34 + i * 4), snap::peek(CHALLENGE_GOALS + i * 4)));
}

extern "C" void snap_on_challenge(uint8_t*, recomp_context* ctx) {
    const int course = (int)ctx->r4;
    if (course < 0 || course >= 7) return;
    fprintf(stderr, "[challenge] course %d: %d, goal %d\n", course, (int)ctx->r5, (int)snap::peek(CHALLENGE_GOALS + course * 4));
    award(snap::achievements::from_challenge(course, (int32_t)ctx->r5, snap::peek(CHALLENGE_GOALS + course * 4)));
}
#endif

// Runs as dmaLoadOverlay(Overlay* a0) starts. Overlay: ROM start, ROM end, RAM address, ...
extern "C" void snap_on_overlay_load(uint8_t* rdram, recomp_context* ctx) {
    memory = rdram;
    uint32_t rom = MEM_W(0, ctx->r4), rom_end = MEM_W(4, ctx->r4);
    int32_t ram = MEM_W(8, ctx->r4);
    fprintf(stderr, "[overlay] %06X-%06X -> %08X\n", (unsigned)rom, (unsigned)rom_end, (unsigned)ram);
    if (rom_end <= rom) return;
#ifdef SNAP_FR
    award(snap::achievements::from_save(saved_word));  // between two scenes: often enough
#endif
    { std::lock_guard lock(photo.lock); photo.buffer = 0; }  // the screen that showed it is gone
    unload_overlays(ram, rom_end - rom);
    load_overlays(rom, ram, rom_end - rom);
    snap::overlay_loads++;
    // The course's code stays until something loads over it; the title does not, but ends it too.
    static int32_t course_start, course_end;
    if (rom == COURSE_ROM) {
        course_start = ram, course_end = ram + (rom_end - rom);
        snap::in_course = true;
    } else if (rom == TITLE_ROM || (ram < course_end && ram + (int32_t)(rom_end - rom) > course_start)) {
        snap::in_course = false;
    }
    at_title = rom == TITLE_ROM || (at_title && ram >= title_end);
    if (rom == TITLE_ROM) title_end = ram + (rom_end - rom);
    if (rom == TITLE_ROM) snap_menu_mark = 0, snap::openings++;  // no menu left
}

extern "C" uint32_t snap_on_scene(uint8_t* rdram, uint32_t scene) {
    if (snap::change_scene != nullptr) scene = snap::change_scene(rdram, scene);
    fprintf(stderr, "[scene] %u\n", (unsigned)scene);
    snap::scene = (int)scene;
    return scene;
}

extern "C" { int snap_menu_mark; }
static snap::Touch touch;

bool snap::in_options() {
#ifdef SNAP_FR
    return at_title && peek(0x800E87C4) >> 24 == 8;  // the step the title is at
#else
    return false;
#endif
}

void snap::tap(float x, float y) {
    if (in_course) return;
    const float scale = display.height / 240.0f;  // a 4:3 picture in the middle
    touch.tap((x - (display.width - 320 * scale) / 2) / scale, y / scale);
}

void snap::touch_input(uint16_t* buttons, float* x, float* y) {
    if (in_course || *buttons != 0 || *x != 0 || *y != 0) return touch.cancel();
    Mark mark;
#ifdef SNAP_FR
    if (snap_menu_mark) {
        constexpr uint32_t FOCUS_MARK = 0x803A6A80;
        auto value = [](uint32_t at) { return std::bit_cast<float>(peek(FOCUS_MARK + at)); };
        mark = {true, value(0x08), value(0x0C), value(0x18), value(0x1C)};
    }
#endif
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    const Touch::Input input = touch.step(std::chrono::duration_cast<std::chrono::milliseconds>(now).count(), mark);
    *buttons = input.buttons, *x = input.x, *y = input.y;
}

// Free look. Method of apply_mouse_look in Snap64Recomp (GPL-3.0): the view's angles are changed where
// the game keeps them, and only when its own stick code runs. Names are the decompilation's.
namespace view {
constexpr uint32_t DIRECTION = 0x80381ADC;  // 0 to 3: side of the ZERO-ONE, -1: zoomed in, -2: changing
constexpr uint32_t PITCH = 0x80381AEC, YAW = 0x80381BA8, MIN_PITCH = 0x80381BCC, MAX_PITCH = 0x80381BD0;
constexpr uint32_t ZOOMED_TURN = 0x80381B2C, ZOOMED_HELD = 0x80381BE8, INPUT_DISABLED = 0x80381BEC, PAUSED = 0x80381C00;
constexpr uint32_t PHOTOS = 0x800AEB9C, DEMO_SCRIPT = 0x803AE038, REVERSED = 0x803AE041;  // the second is an option of the game
static bool turned;
}

bool snap::credits() { return scene >= 17 && scene <= 20; }
bool snap::paused() { return peek(view::PAUSED) >> 24 != 0; }

extern "C" int snap_looked(void) { return view::turned; }

extern "C" void snap_look(uint8_t* rdram, recomp_context* ctx) {
    using namespace view;
    using clock = std::chrono::steady_clock;
    auto word = [&](uint32_t a) -> int32_t& { return *reinterpret_cast<int32_t*>(rdram + (a & 0x7FFFFC)); };
    auto angle = [&](uint32_t a) -> float& { return *reinterpret_cast<float*>(rdram + (a & 0x7FFFFC)); };
    static clock::time_point last;
    const auto now = clock::now();
    const float gap = std::chrono::duration<float>(now - last).count(), seconds = std::min(gap, 0.1f);
    last = now;
    turned = false;
    float turn_x = snap::turn_x.exchange(0), turn_y = snap::turn_y.exchange(0);
    if (gap > 0.2f) turn_x = turn_y = 0;  // the game held the view meanwhile: quarter turn, message
    if (word(DEMO_SCRIPT) != 0) return;
    if (word(PHOTOS) > 0) award(snap::achievements::bit(snap::achievements::FIRST_PHOTO));
    // The cartridge looks down when the stick goes up. Here up is up, unless the option reverses it.
    ctx->r3 = -ctx->r3;
    const bool zoomed = word(DIRECTION) == -1;
    if (word(DIRECTION) < -1 || word(INPUT_DISABLED) != 0) return;
    if (zoomed && (word(ZOOMED_TURN) != 0 || word(ZOOMED_HELD) != 0)) return;
    const float speed = (zoomed ? 0.9f : 2.0f) * seconds;  // radians, at full tilt
    // The view turns as much as the console, zoomed in or not: it then feels like a camera.
    const bool aim = snap::gyro == 2 || (snap::gyro == 1 && zoomed);
    // Players turn the console three times less than they tilt it: twice the angle, chosen from a test on the console.
    const float x = snap::look_x * speed + aim * turn_x * 2;
    const float y = snap::look_y * speed * (rdram[REVERSED - 0x80000000 ^ 3] == 1 ? -1 : 1) + aim * turn_y;
    angle(YAW) += x;
    if (y != 0) angle(PITCH) = std::clamp(angle(PITCH) + y, angle(MIN_PITCH), std::max(angle(MIN_PITCH), angle(MAX_PITCH)));
    turned = std::fabs(x) + std::fabs(y) > 0.002f;
}

extern "C" uint32_t snap_ai_length(void) { return ultramodern::get_remaining_audio_bytes(); }

// libultra functions the runtime lacks. Watchpoint: a debugging aid, nothing to do.
// Controller Pak: none connected, PFS_ERR_NOPACK.
extern "C" void __osSetWatchLo_recomp(uint8_t*, recomp_context*) {}
extern "C" void __osContRamRead_recomp(uint8_t*, recomp_context* ctx) { ctx->r2 = 1; }
extern "C" void __osContRamWrite_recomp(uint8_t*, recomp_context* ctx) { ctx->r2 = 1; }

// The runtime quits when a task fails. A bad command list only costs a few milliseconds of sound.
static RspExitReason run_audio(uint8_t* rdram, uint32_t ucode_addr) {
    const RspExitReason reason = aspMain(rdram, ucode_addr);
    if (reason != RspExitReason::Broke) {
        static unsigned failures;
        if (failures++ < 10) fprintf(stderr, "[error] audio task %u abandoned, reason %d\n", snap::audio_tasks.load(), (int)reason);
    }
    return RspExitReason::Broke;
}

static RspUcodeFunc* get_rsp_microcode(const OSTask* task) {
    if (task->t.type != M_AUDTASK) {
        fprintf(stderr, "[error] unknown RSP task type %u\n", (unsigned)task->t.type);
        return nullptr;
    }
    snap::audio_tasks++;
    return run_audio;
}

static const std::u8string GAME_ID = u8"pokemonsnap";

recomp::RomValidationError snap::load(const std::filesystem::path& data_dir, const std::filesystem::path& rom) {
    recomp::register_config_path(data_dir);
    achievements_file = data_dir / "achievements.txt";
    load_achievements();
    recomp::overlays::register_overlays(
        {.code_sections = section_table, .num_code_sections = ARRLEN(section_table), .total_num_sections = num_sections},
        {.table = overlay_sections_by_index, .len = ARRLEN(overlay_sections_by_index)});
    recomp::GameEntry game{};
    game.rom_hash = ROM_HASH;
    game.internal_name = "POKEMON SNAP";
    game.display_name = "Pokemon Snap";
    game.game_id = GAME_ID;
    game.mod_game_id = "pokemonsnap";
    game.save_type = recomp::SaveType::AllowAll;  // the game probes FlashRAM before using EEPROM
    game.is_enabled = true;
    game.entrypoint_address = get_entrypoint_address();
    game.entrypoint = recomp_entrypoint;
    recomp::register_game(game);
    return recomp::select_rom(rom, GAME_ID);
}

void snap::run(recomp::Configuration& config) {
    config.project_version = {0, 1, 0};
    // The runtime's imitation of the N64's sound queue refuses a delivery whenever two wait, and each
    // refusal costs three. Report what is really queued instead: see Sound.
    setenv("N64MR_AI_VIRTUAL", "0", 1);
    // The game waits for the task that fills a buffer before it delivers it (auThreadMain, 0x800216E4), so
    // the runtime must not look for stale ones as it does for Pokemon Stadium: it dropped 3 % of the sound.
    psr_ai_play_now = true;
    config.rsp_callbacks.get_rsp_microcode = get_rsp_microcode;
    config.audio_callbacks.queue_samples = [](int16_t* samples, size_t count) { sound.push(samples, count); };
    config.audio_callbacks.get_frames_remaining = [] { return sound.remaining(); };
    recomp::start_game(GAME_ID, "");
    recomp::start(config);
}
