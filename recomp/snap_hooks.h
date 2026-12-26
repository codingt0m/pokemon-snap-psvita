// Functions called by the hooks in snap.toml. Included by all generated code.
#ifndef SNAP_HOOKS_H
#define SNAP_HOOKS_H
#include "recomp.h"
#ifdef __cplusplus
extern "C" {
#endif
// Registers the functions of the overlay described by the Overlay* in a0.
void snap_on_overlay_load(uint8_t* rdram, recomp_context* ctx);
// The scene v1 is about to run. Returns the one to run.
uint32_t snap_on_scene(uint8_t* rdram, uint32_t scene);
// Audio bytes still queued, as the AI_LEN register would report.
uint32_t snap_ai_length(void);
// The player's stick, as the game is about to use its vertical position in v1.
void snap_look(uint8_t* rdram, recomp_context* ctx);
// 1 when snap_look just turned the view: the tutorial then considers the stick used.
int snap_looked(void);
// A picture is about to be drawn into the buffer a3 through the camera a1 (its size is on the stack).
void snap_on_photo(uint8_t* rdram, recomp_context* ctx);
// The sprites that follow are cut at a0 (left), a1 (right), a2 and a3.
void snap_on_sprite_limits(recomp_context* ctx);
// A photo is about to be halved to the size the menus show.
void snap_on_photo_halved(uint8_t* rdram, recomp_context* ctx);
// A photo handed to the professor has its score: its record is in the stack at 0x2C.
void snap_on_photo_judged(uint8_t* rdram, recomp_context* ctx);
// The course a0 has a new record in the challenge, a1.
void snap_on_challenge(uint8_t* rdram, recomp_context* ctx);
// The menus show the mark on what is selected.
extern int snap_menu_mark;
// libultra functions the runtime does not implement (vita/snap.cpp).
void __osSetWatchLo_recomp(uint8_t* rdram, recomp_context* ctx);
void __osContRamRead_recomp(uint8_t* rdram, recomp_context* ctx);
void __osContRamWrite_recomp(uint8_t* rdram, recomp_context* ctx);
#ifdef __cplusplus
}
#endif
#endif
