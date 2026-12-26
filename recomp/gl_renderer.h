// Shows the game through GSBall's F3DEX2 renderer (OpenGL ES 2: vitaGL or Mesa).
#ifndef GL_RENDERER_H
#define GL_RENDERER_H
#include <atomic>
#include <memory>

#include "ultramodern/ultramodern.hpp"

namespace snap {

// What the machine provides. Both are called on the graphics thread.
struct Display {
    int width, height;
    void (*init)();  // creates the GL context
    void (*swap)();  // shows the finished picture
    const char* known_programs;  // shader programs to build before the game starts
    const char* new_programs;    // where those met while playing are added
    const char* messages;        // written by tools/messages.py: see Message
    void (*on_list)(const uint8_t* rdram, const OSTask* task);  // before each display list, or null
};
extern Display display;  // defined by the host

// Shown over the game for two seconds. In the order of MESSAGES in tools/messages.py.
enum Message { GYRO_OFF, GYRO_ZOOM, GYRO_ON, PHOTO_SAVED, PHOTO_NONE, PHOTO_FAILED, GYRO_OPTION_OFF, GYRO_OPTION_ZOOM, GYRO_OPTION_ON };
constexpr int GYRO_OPTION_TOP = 472;  // where the options show theirs
void show_message(Message message);

extern std::atomic<unsigned> images;    // display lists drawn
extern std::atomic<unsigned> triangles; // in the last one
extern std::atomic<unsigned> focus_dots; // pictures shown with a Pokemon in focus
extern std::atomic<unsigned> unknown_commands;
extern std::atomic<unsigned> draw_us, show_us;  // time spent drawing and showing, added up

std::unique_ptr<ultramodern::renderer::RendererContext> create_renderer(
    uint8_t* rdram, ultramodern::renderer::WindowHandle, bool);

}  // namespace snap
#endif
