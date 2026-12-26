// Follows vita_renderer.cpp of GSBall (GPL-3.0), without what only Pokemon Stadium 2 needs.
#include "gl_renderer.h"
#include "snap_game.h"

#include <chrono>
#include <cstdio>
#include <cstring>

#include "gles/gles_includes.h"
#include "gles/n64_renderer.hpp"
#include "librecomp/addresses.hpp"

extern "C" uint32_t psr_gfx_tasks_pending();

namespace snap {

std::atomic<unsigned> images, triangles, focus_dots, unknown_commands, draw_us, show_us;

static std::atomic<int> message{-1};
static std::atomic<std::chrono::steady_clock::rep> message_end;

void show_message(Message m) {
    message_end = (std::chrono::steady_clock::now() + std::chrono::seconds(2)).time_since_epoch().count();
    message = m;
}

namespace {

constexpr uint32_t kAddress = 0x03FFFFFF;

// Adds the time until the end of the block to a counter.
struct Timer {
    std::atomic<unsigned>& total;
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    ~Timer() {
        total += std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count();
    }
};

struct GlRenderer final : ultramodern::renderer::RendererContext {
    uint8_t* rdram;
    std::unique_ptr<n64gfx::Renderer> n64;
    // What the screen shows now: VI origin, plain colour (0: a picture) and display lists drawn.
    struct Shown {
        uint32_t origin, plain;
        unsigned lists;
        int message;
        bool operator==(const Shown&) const = default;
    } shown{~0u, 0, 0, -1};
    GLuint message_texture = 0;
    int message_drawn = -1;  // the one in the texture

    explicit GlRenderer(uint8_t* rdram) : rdram(rdram) {
        display.init();
        n64gfx::Config config;
        config.scale = 1;
        config.output_width = display.width;
        config.output_height = display.height;
        config.direct_to_screen = false;
        config.sharp_3d = true;
        n64 = std::make_unique<n64gfx::Renderer>(rdram, config);
        const char* lists[] = {display.known_programs, display.new_programs};
        const size_t programs = n64->precompile(lists, 2, nullptr, nullptr);
        fprintf(stderr, "[gfx] %zu programs prepared\n", programs);
        n64->set_program_list(display.new_programs);
        n64->prepare_images();
        setup_result = ultramodern::renderer::SetupResult::Success;
        chosen_api = ultramodern::renderer::GraphicsApi::Auto;
    }
    bool valid() override { return true; }
    bool update_config(const ultramodern::renderer::GraphicsConfig&,
                       const ultramodern::renderer::GraphicsConfig&) override { return false; }
    void enable_instant_present() override {}
    void send_dummy_workload(uint32_t) override { update_screen(); }
    void shutdown() override {}
    uint32_t get_display_framerate() const override { return N64_VI_HZ; }
    float get_resolution_scale() const override { return 1.0f; }

    void send_dl(const OSTask* task) override {
        const uint32_t list = static_cast<uint32_t>(task->t.data_ptr) & kAddress;
        if (display.on_list) display.on_list(rdram, task);
        Timer timer{draw_us};
        // The credits keep what waits its turn just beyond the N64's picture.
        n64->set_wide(!snap::credits(), !in_course, openings);
        n64->process_dl(list);
        n64->end_frame();
        triangles = n64->last_stats().triangles;
        unknown_commands += n64->last_stats().unknown_commands;
        images++;
    }

    // 1 << 24 | 0xRRGGBB when the VI shows one colour: output off, or one line repeated.
    uint32_t plain_colour(const ultramodern::renderer::ViRegs& vi, uint32_t origin) const {
        if (vi.VI_H_START_REG == 0) return 1u << 24;
        if ((vi.VI_Y_SCALE_REG & 0xFFF) != 0 || origin + 4 > recomp::mem_size) return 0;
        uint32_t word;
        memcpy(&word, rdram + (origin & ~3u), 4);
        if ((vi.VI_STATUS_REG & 3) == 3) return 1u << 24 | word >> 8;
        uint32_t p = origin & 2 ? word & 0xFFFF : word >> 16;
        auto five = [](uint32_t v) { return (v & 31) * 255 / 31; };
        return 1u << 24 | five(p >> 11) << 16 | five(p >> 6) << 8 | five(p >> 1);
    }

    // A Pokemon is in focus: the game's processor paints a red dot in the middle of the finished
    // picture, in RDRAM. The picture is on the GPU, so the dot is moved to the screen.
    void show_focus_dot(uint32_t origin) {
        for (uint32_t first_line : {0u, 640u}) {
            const uint32_t dot = origin - first_line + (117 * 320 + 157) * 2;
            auto pixel = [&](int x, int y) -> uint16_t& {
                return *reinterpret_cast<uint16_t*>(rdram + ((dot + (y * 320 + x) * 2) ^ 2));
            };
            if (origin < first_line || dot + 5 * 640 > recomp::mem_size || pixel(2, 2) != 0xF801 || pixel(0, 2) != 0xF801) continue;
            focus_dots++;
            for (int i = 0; i < 25; i++) pixel(i % 5, i / 5) = 0;  // the game may not paint it next time
            const float scale = display.height / 240.0f, left = (display.width - 320 * scale) / 2;
            glEnable(GL_SCISSOR_TEST);
            glClearColor(1, 0, 0, 1);
            for (int i = 0; i < 2; i++) {  // no corners
                const float x = 157 + i, y = 117 + !i, w = 5 - 2 * i, h = 3 + 2 * i;
                glScissor(left + x * scale, (240 - y - h) * scale, w * scale, h * scale);
                glClear(GL_COLOR_BUFFER_BIT);
            }
            glDisable(GL_SCISSOR_TEST);
        }
    }

    // The file: 256 colours, then a byte per pixel, one message under the other.
    void show_text(int m) {
        constexpr int W = 640, H = 56;
        if (m != message_drawn) {
            std::vector<uint32_t> pixels(W * H);
            uint32_t colours[256];
            uint8_t line[W];
            FILE* f = fopen(display.messages, "rb");
            if (f == nullptr) return;
            bool read = fread(colours, sizeof colours, 1, f) == 1 && fseek(f, m * W * H, SEEK_CUR) == 0;
            for (int y = 0; y < H && read; y++) {
                read = fread(line, W, 1, f) == 1;
                for (int x = 0; x < W; x++) pixels[y * W + x] = colours[line[x]];
            }
            fclose(f);
            if (!read) return;
            if (message_texture == 0) glGenTextures(1, &message_texture);
            glBindTexture(GL_TEXTURE_2D, message_texture);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            for (auto wrap : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glTexParameteri(GL_TEXTURE_2D, wrap, GL_CLAMP_TO_EDGE);
            for (auto filter : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, filter, GL_NEAREST);
            message_drawn = m;
        }
        n64->draw_over(message_texture, (display.width - W) / 2, m >= GYRO_OPTION_OFF ? GYRO_OPTION_TOP : 24, W, H);
    }

    void update_screen() override {
        const auto* vi = ultramodern::renderer::get_vi_regs();
        if (vi == nullptr) return;
        const uint32_t origin = vi->VI_ORIGIN_REG & kAddress;
        if (std::chrono::steady_clock::now().time_since_epoch().count() > message_end) message = -1;
        const int now = message, line = now < 0 && in_options() ? GYRO_OPTION_OFF + gyro : now;
        const Shown next{origin, plain_colour(*vi, origin), images, line};
        // Same picture, or the next list waits and this buffer was already shown: draw instead.
        if (next == shown || (psr_gfx_tasks_pending() != 0 && origin == shown.origin)) return;
        shown = next;
        Timer timer{show_us};
        if (next.plain != 0) {
            n64->present_colour(next.plain & 0xFFFFFF);
            // The slow general program drew a new effect: build its own while the screen is plain.
            if (n64->stand_ins() != 0) n64->build_stand_in();
        } else if (!n64->present(origin, vi->VI_V_START_REG) &&
                   // A picture the processor wrote itself.
                   !n64->present_memory(origin, vi->VI_WIDTH_REG, vi->VI_STATUS_REG, vi->VI_X_SCALE_REG)) {
            n64->present_colour(0);
        } else {
            show_focus_dot(origin);
        }
        if (next.message >= 0) show_text(next.message);
        display.swap();
    }
};

}  // namespace

std::unique_ptr<ultramodern::renderer::RendererContext> create_renderer(
    uint8_t* rdram, ultramodern::renderer::WindowHandle, bool) {
    return std::make_unique<GlRenderer>(rdram);
}

}  // namespace snap
