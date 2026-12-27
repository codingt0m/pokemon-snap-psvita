// Pokemon Snap on N64ModernRuntime. Picture through vitaGL. Journal in ux0:data/PokemonSnapVita/journal.txt. START + SELECT quits.
// Structure follows GSBall's Vita host (GPL-3.0) and psnap-3ds's Snap glue (MIT).
#include <sys/time.h>
#include <psp2/audioout.h>
#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/motion.h>
#include <psp2/photoexport.h>
#include <psp2/power.h>
#include <psp2/sysmodule.h>
#include <psp2/touch.h>
#include <png.h>
#include <vitaGL.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <exception>
#include <mutex>
#include <thread>
#include <vector>

#include "debugScreen.h"
#include "gl_renderer.h"
#include "snap_game.h"
#include "trophies.h"

#define ROM_PATH "ux0:data/PokemonSnapVita/pokemonsnap.z64"
#define DATA_DIR "ux0:data/PokemonSnapVita"

// Same budget as GSBall: 128 MiB heap (holds the ROM) beside the 32 MiB of N64 memory.
extern "C" {
int _newlib_heap_size_user = 128 * 1024 * 1024;
int _pthread_stack_default_user = 1024 * 1024;
}

static std::atomic<unsigned> vi_count;

// Called by the patched runtime for every thread it names.
struct Thread { SceUID id; char name[24]; uint64_t clocks; };
static std::vector<Thread> threads;
static std::mutex threads_mutex;
extern "C" void psr_vita_register_thread(const char* name) {
    // A core each for drawing, for the sound's calculation and for the game, whose threads run one at a
    // time. Measured by GSBall: left to itself the Vita often puts the sound on the core that draws.
    const int core = !strcmp(name, "Gfx Thread") ? SCE_KERNEL_CPU_MASK_USER_1 :
                     !strcmp(name, "SP Task Thread") ? SCE_KERNEL_CPU_MASK_USER_2 :
                     !strncmp(name, "Game Thread", 11) ? SCE_KERNEL_CPU_MASK_USER_0 : 0;
    if (core != 0) sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), core);
    Thread t{sceKernelGetThreadId(), {}, 0};
    snprintf(t.name, sizeof t.name, "%s", name);
    std::lock_guard lock(threads_mutex);
    std::erase_if(threads, [&](const Thread& o) { return o.id == t.id; });
    threads.push_back(t);
}

// "[cpu] name=share%(core)" of every thread above 1% since the last call.
static void log_threads(uint64_t elapsed_us) {
    std::lock_guard lock(threads_mutex);
    fprintf(stderr, "[cpu]");
    std::erase_if(threads, [&](Thread& t) {
        SceKernelThreadInfo info{};
        info.size = sizeof info;
        if (sceKernelGetThreadInfo(t.id, &info) < 0) return true;  // ended
        unsigned share = (info.runClocks - t.clocks) * 100 / elapsed_us;
        t.clocks = info.runClocks;
        if (share > 0) fprintf(stderr, " %s=%u%%(%d)", t.name, share, info.lastExecutedCpuId);
        return false;
    });
    fprintf(stderr, "\n");
}

// C++ clocks (steady_clock too) read the first function, the threads' timed waits the second, and both
// follow the console's time, which it can set while the game runs: +3.9 s seen once. The time is
// read once here, then follows the processor's own counter.
extern "C" int __real__gettimeofday_r(struct _reent*, struct timeval*, void*);
static int64_t stable_time_us() {
    static const int64_t start = [] {
        struct timeval now{};
        __real__gettimeofday_r(_REENT, &now, nullptr);
        return now.tv_sec * 1000000LL + now.tv_usec - (int64_t)sceKernelGetProcessTimeWide();
    }();
    return start + (int64_t)sceKernelGetProcessTimeWide();
}
extern "C" int __wrap__gettimeofday_r(struct _reent*, struct timeval* tv, void*) {
    const int64_t us = stable_time_us();
    if (tv) tv->tv_sec = us / 1000000, tv->tv_usec = us % 1000000;
    return 0;
}
extern "C" int __wrap_clock_gettime(clockid_t, struct timespec* ts) {
    const int64_t us = stable_time_us();
    ts->tv_sec = us / 1000000, ts->tv_nsec = us % 1000000 * 1000;
    return 0;
}

// Same settings as GSBall: 80 MiB stay free for the N64 memory and the thread stacks. No wait at
// each swap, which would hold up the next picture.
static void init_gl() {
    vglInitExtended(1024 * 1024, 960, 544, 80 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    start_trophies();  // draws its dialog, at the screen's pace
    vglWaitVblankStart(GL_FALSE);
}
// Leaving while a picture is being drawn crashes the console's graphics library: done between two pictures.
static std::atomic<bool> closing;
static void swap() {
    vglSwapBuffers(GL_FALSE);
    if (!closing) return;
    glFinish();
    sceKernelExitProcess(0);
}
snap::Display snap::display = {960, 544, init_gl, swap,
                               "app0:shaders.txt", DATA_DIR "/shaders/list.txt", "app0:messages.bin"};

// The BGM port takes the game's own rate, so nothing is resampled. The hardware still reads a block
// after sceAudioOutOutput returns: two blocks in turn.
static void play_sound() {
    constexpr int FRAMES = 512;
    const int port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, FRAMES, 32000, SCE_AUDIO_OUT_MODE_STEREO);
    if (port < 0) {
        fprintf(stderr, "[error] no sound: 0x%08X\n", (unsigned)port);
        return;
    }
    std::thread([port] {
        sceKernelChangeThreadPriority(0, 64);  // nearly always asleep, and must not be late
        psr_vita_register_thread("Sound");
        alignas(64) static int16_t blocks[2][FRAMES * 2];
        for (int i = 0;; i ^= 1) {
            snap::sound.pull(blocks[i], FRAMES);
            sceAudioOutOutput(port, blocks[i]);
        }
    }).detach();
}

// Buttons: see the table in README.md.
static void next_gyro();

static bool get_input(int port, uint16_t* buttons, float* x, float* y) {
    if (port != 0) return false;
    SceCtrlData pad{};
    if (sceCtrlPeekBufferPositive(0, &pad, 1) <= 0) return false;
    static const struct { uint32_t vita; uint16_t n64; } map[] = {
        {SCE_CTRL_CROSS, 0x8000},    {SCE_CTRL_CIRCLE, 0x4000}, {SCE_CTRL_LTRIGGER, 0x2000},
        {SCE_CTRL_START, 0x1000},    {SCE_CTRL_RTRIGGER, 0x0010}, {SCE_CTRL_SQUARE, 0x0004},
    };
    uint16_t state = 0;
    for (auto& m : map) if (pad.buttons & m.vita) state |= m.n64;
    auto axis = [](uint8_t raw) {
        int v = raw - 128;
        return std::abs(v) < 16 ? 0.0f : std::max(v / 127.0f, -1.0f);
    };
    const float left_x = axis(pad.lx), left_y = -axis(pad.ly);
    *x = *y = 0;
    if (pad.buttons & SCE_CTRL_LEFT) *x = -1;
    if (pad.buttons & SCE_CTRL_RIGHT) *x = 1;
    if (pad.buttons & SCE_CTRL_DOWN) *y = -1;
    if (pad.buttons & SCE_CTRL_UP) *y = 1;
    const bool riding = snap::in_course && !snap::paused();
    float look_x = axis(pad.rx), look_y = -axis(pad.ry);
    if (riding) {
        // The directional pad aims, as the N64's stick; the left stick has the C buttons.
        // Free look on the right one, finer near the centre.
        look_x *= std::abs(look_x), look_y *= std::abs(look_y);
        // One direction at a time, and only when pushed well over half way.
        if (std::max(std::abs(left_x), std::abs(left_y)) > 0.6f) {
            if (std::abs(left_x) > std::abs(left_y)) state |= left_x < 0 ? 0x0002 : 0x0001;  // a quarter turn left, right
            else state |= left_y > 0 ? 0x0008 : 0x0004;  // look back, Poke Flute
        }
    } else {
        // In menus all three are the stick.
        if (*x == 0 && *y == 0) *x = left_x, *y = left_y;
        if (*x == 0 && *y == 0) *x = look_x, *y = look_y;
    }
    snap::look_x = riding ? look_x : 0;
    snap::look_y = riding ? look_y : 0;
    *buttons = state;
    // The panel counts 1920x1088 points.
    static bool touched;
    SceTouchData panel{};
    const bool now = sceTouchPeek(SCE_TOUCH_PORT_FRONT, &panel, 1) > 0 && panel.reportNum > 0;
    if (now && !touched) {
        if (snap::in_options() && panel.report[0].y / 2 >= snap::GYRO_OPTION_TOP) next_gyro();
        else snap::tap(panel.report[0].x / 2.0f, panel.report[0].y / 2.0f);
    }
    touched = now;
    snap::touch_input(buttons, x, y);
    return true;
}

static ultramodern::input::connected_device_info_t get_device(int port) {
    using namespace ultramodern::input;
    return {port == 0 ? Device::Controller : Device::None, Pak::None};
}

extern "C" void psr_audio_task_profile(uint64_t* count, uint64_t* total_us, uint64_t* max_us);  // events.cpp

// Sends the photo on the screen to the console's Photos application.
static void export_photo() {
    const snap::Picture photo = snap::shown_photo();
    if (photo.rgb.empty()) return snap::show_message(snap::PHOTO_NONE);
    png_image image{};
    image.version = PNG_IMAGE_VERSION;
    image.width = photo.width, image.height = photo.height;
    image.format = PNG_FORMAT_RGB;
    const char* path = DATA_DIR "/photo.png";
    int result = png_image_write_to_file(&image, path, 0, photo.rgb.data(), 0, nullptr) ? 0 : -1;
    if (result == 0) result = sceSysmoduleLoadModule(SCE_SYSMODULE_PHOTO_EXPORT);
    if (result >= 0) {
        // Version and size of the working memory: as in VitaShell (io_process.c).
        static const char32_t game[] = U"Pokémon Snap";
        PhotoExportParam param{};
        param.version = 0x03150021;
        param.gameTitle = reinterpret_cast<const SceWChar32*>(game);
        std::vector<uint64_t> work(64 * 1024 / 8);
        char out[1024];
        result = scePhotoExportFromFile(path, &param, work.data(), nullptr, nullptr, out, sizeof out);
        sceSysmoduleUnloadModule(SCE_SYSMODULE_PHOTO_EXPORT);
    }
    sceIoRemove(path);
    fprintf(stderr, "[photo] %dx%d sent to the gallery: 0x%08X\n", photo.width, photo.height, (unsigned)result);
    snap::show_message(result < 0 ? snap::PHOTO_FAILED : snap::PHOTO_SAVED);
}

static void next_gyro() {
    const int mode = (snap::gyro + 1) % 3;
    snap::gyro = mode;
    if (snap::in_course) snap::show_message(static_cast<snap::Message>(snap::GYRO_OFF + mode));
    if (FILE* f = fopen(DATA_DIR "/gyro.txt", "w")) fprintf(f, "%d\n", mode), fclose(f);
}

// SELECT: the next way of using the gyroscope during a ride and in the options, the photo to the gallery elsewhere.
static void select_pressed() {
    if (snap::in_course ? !snap::paused() : snap::in_options()) next_gyro();
    else if (!snap::in_course) export_photo();
}

// Adds what the console turned since the last call. x points right along the screen, y up along it, z out
// of it, and a turn is positive counterclockwise around each.
static void read_motion(uint64_t now) {
    static uint64_t last;
    const float seconds = std::min((now - last) / 1e6f, 0.05f);
    last = now;
    SceMotionState state{};
    if (sceMotionGetState(&state) < 0) return;
    // Left and right: around the vertical, however far back the player leans the console.
    const auto &g = state.acceleration, &w = state.angularVelocity;
    float up_y = g.y, up_z = g.z;
    if (up_y + up_z < 0) up_y = -up_y, up_z = -up_z;
    const float size = std::hypot(up_y, up_z);
    if (size < 0.1f) return;
    const float right = -(w.y * up_y + w.z * up_z) / size * seconds, up = w.x * seconds;
    static float sum_right, sum_up, seen;  // for the journal: the console's own angle checks the unit and the signs
    sum_right += right, sum_up += up, seen += seconds;
    if (seen >= 5) {
        if (std::fabs(sum_right) + std::fabs(sum_up) > 0.1f)
            fprintf(stderr, "[gyro] mode %d, right %.2f up %.2f rad, gravity %.2f %.2f %.2f, orientation %.2f %.2f %.2f %.2f\n", (int)snap::gyro,
                    sum_right, sum_up, g.x, g.y, g.z, state.deviceQuat.x, state.deviceQuat.y, state.deviceQuat.z, state.deviceQuat.w);
        sum_right = sum_up = seen = 0;
    }
    if (snap::in_course && !snap::paused()) snap::turn_x += right, snap::turn_y += up;
    else snap::turn_x = 0, snap::turn_y = 0;
}

// Main thread, about once per millisecond.
static void update(void*) {
    static uint64_t next;
    uint64_t now = sceKernelGetProcessTimeWide();
    if (now >= next) {
        static uint64_t last;
        static unsigned last_images;
        const unsigned images = snap::images, drawn = std::max(images - last_images, 1u);
        uint64_t tasks, audio_us, audio_max;
        psr_audio_task_profile(&tasks, &audio_us, &audio_max);
        size_t video = 0;  // vglMemFree answers 0 for VGL_MEM_ALL
        if (images) for (auto pool : {VGL_MEM_VRAM, VGL_MEM_RAM, VGL_MEM_PHYCONT, VGL_MEM_BUDGET}) video += vglMemFree(pool);
        fprintf(stderr, "[state] t=%us vi=%u images=%u triangles=%u unknown=%u audio=%u overlays=%u course=%d | %.1f images/s, draw %.1f ms, show %.1f ms each, audio %.1f ms (max %.1f), sound gaps %u lost %u, graphics memory free %u KiB\n", (unsigned)(now / 1000000),
                 vi_count.load(), images, snap::triangles.load(), snap::unknown_commands.load(),
                 snap::audio_tasks.load(), snap::overlay_loads.load(), (int)snap::in_course,
                (images - last_images) * 1e6 / (now - last), snap::draw_us.exchange(0) / 1e3 / drawn,
                snap::show_us.exchange(0) / 1e3 / drawn, audio_us / 1e3 / std::max<uint64_t>(tasks, 1), audio_max / 1e3,
                snap::sound.gaps, snap::sound.lost, (unsigned)(video / 1024));
        log_threads(now - last);
        last = now;
        last_images = images;
        next = now + 5000000;
    }
    static uint64_t next_motion;
    if (now >= next_motion) read_motion(now), next_motion = now + 4000;
    SceCtrlData pad{};
    sceCtrlPeekBufferPositive(0, &pad, 1);
    // SELECT counts when released, and not if START came too: that closes the game.
    static bool select_alone, select_held;
    const bool select = pad.buttons & SCE_CTRL_SELECT;
    if (select && !select_held) select_alone = true;
    if (pad.buttons & SCE_CTRL_START) select_alone = false;
    if (!select && select_held && select_alone) select_pressed();
    select_held = select;
    const unsigned quit = SCE_CTRL_START | SCE_CTRL_SELECT;
    static uint64_t closing_at;
    if ((pad.buttons & quit) == quit && !closing) {
        ultramodern::wait_for_saves();
        fprintf(stderr, "[end] closed by the player\n");
        closing = true;
    }
    if (closing && !closing_at) closing_at = sceKernelGetProcessTimeWide();
    if (closing && now > closing_at + 3000000) sceKernelExitProcess(0);  // nothing was drawn any more
}

// Shows the problem until the player closes the application.
[[noreturn]] static void stop(const char* why) {
    fprintf(stderr, "[error] %s\n", why);
    psvDebugScreenPrintf("\e[H\e[2J\n%s\n\nSTART : quitter\n", why);  // clears the loading picture
    SceCtrlData pad{};
    while (!(pad.buttons & SCE_CTRL_START)) sceCtrlReadBufferPositive(0, &pad, 1);
    sceKernelExitProcess(1);
    __builtin_unreachable();
}

// The same picture as the console's own splash, so that starting is one still image until the game draws.
// 256 colours (RGBA), then a byte per pixel, from build/art/loading.bin. Without it the screen stays black.
static void show_loading() {
    SceDisplayFrameBuf screen{};
    screen.size = sizeof screen;
    sceDisplayWaitVblankStart();  // the debug screen is only set from the next refresh on
    if (sceDisplayGetFrameBuf(&screen, SCE_DISPLAY_SETBUF_NEXTFRAME) < 0 || !screen.base) return;
    FILE* f = fopen("app0:loading.bin", "rb");
    if (!f) return;
    uint32_t colours[256];
    uint8_t line[960];
    if (fread(colours, sizeof colours, 1, f) == 1)
        for (int y = 0; y < 544 && fread(line, sizeof line, 1, f) == 1; y++)
            for (int x = 0; x < 960; x++) static_cast<uint32_t*>(screen.base)[y * screen.pitch + x] = colours[line[x]];
    fclose(f);
}

int main() {
    sceIoMkdir("ux0:data", 0777);
    sceIoMkdir(DATA_DIR, 0777);
    // The last four games keep their journals: journal-1.txt is the one before this.
    sceIoRemove(DATA_DIR "/journal-4.txt");
    sceIoRename(DATA_DIR "/journal-3.txt", DATA_DIR "/journal-4.txt");
    sceIoRename(DATA_DIR "/journal-2.txt", DATA_DIR "/journal-3.txt");
    sceIoRename(DATA_DIR "/journal-1.txt", DATA_DIR "/journal-2.txt");
    sceIoRename(DATA_DIR "/journal.txt", DATA_DIR "/journal-1.txt");
    freopen(DATA_DIR "/journal.txt", "w", stderr);
    setvbuf(stderr, nullptr, _IONBF, 0);  // a crash keeps everything written before it
    std::set_terminate([] {
        try {
            if (auto e = std::current_exception()) std::rethrow_exception(e);
            fprintf(stderr, "[error] terminate without exception\n");
        } catch (const std::exception& e) {
            fprintf(stderr, "[error] uncaught exception: %s\n", e.what());
        } catch (...) {
            fprintf(stderr, "[error] uncaught exception\n");
        }
        abort();
    });
    fprintf(stderr, "Pokemon Snap Vita, built " __DATE__ " " __TIME__ "\n");
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    sceMotionStartSampling();
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
    if (FILE* f = fopen(DATA_DIR "/gyro.txt", "r")) {
        int mode;
        if (fscanf(f, "%d", &mode) == 1 && mode >= 0 && mode < 3) snap::gyro = mode;
        fclose(f);
    }
    psvDebugScreenInit();
    show_loading();

    auto rom = snap::load(DATA_DIR, ROM_PATH);
    fprintf(stderr, "ROM check: %d (0 = good)\n", (int)rom);
    if (rom == recomp::RomValidationError::FailedToOpen) stop("ROM absente : " ROM_PATH);
    if (rom != recomp::RomValidationError::Good) stop("Ce n'est pas la ROM attendue de Pokemon Snap");

    play_sound();
    recomp::Configuration config{};
    config.renderer_callbacks.create_render_context = snap::create_renderer;
    config.input_callbacks.get_input = get_input;
    config.input_callbacks.get_connected_device_info = get_device;
    config.gfx_callbacks.create_window = [](void*) -> ultramodern::renderer::WindowHandle { return {}; };
    config.gfx_callbacks.update_gfx = update;
    config.events_callbacks.vi_callback = [] { vi_count++; };
    config.error_handling_callbacks.message_box = [](const char* msg) { fprintf(stderr, "[error] %s\n", msg); };
    snap::run(config);
    return 0;
}
