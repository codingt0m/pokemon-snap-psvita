// The console's own trophies, trophy n for achievement n (recomp/achievements.hpp). Homebrew needs the plugin
// NoTrpDrm: without it, or without the pack in sce_sys/trophy, the game runs without trophies.
#pragma once

// Installs the pack at the first start, through a dialog of the system, then unlocks what
// snap::achievements_got holds from a thread of its own. Call once vitaGL is ready, on its thread.
void start_trophies();
