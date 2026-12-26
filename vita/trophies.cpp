#include "trophies.h"

#include <psp2/common_dialog.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/sysmodule.h>
#include <vitaGL.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <thread>

#include "achievements.hpp"
#include "snap_game.h"

// VitaSDK has SceNpTrophy_stub but no header for it.
extern "C" {
struct SceNpTrophySetupDialogParam {
    int sdkVersion;
    SceCommonDialogParam commonParam;
    int context;
    int options;
    uint8_t reserved[128];
};
struct SceNpTrophyFlagArray { uint32_t bits[4]; };
int sceNpTrophyInit(void* opt);
int sceNpTrophyCreateContext(int* context, const char* commId, const void* commSign, uint64_t options);
int sceNpTrophySetupDialogInit(SceNpTrophySetupDialogParam* param);
SceCommonDialogStatus sceNpTrophySetupDialogGetStatus(void);
int sceNpTrophySetupDialogTerm(void);
int sceNpTrophyCreateHandle(int* handle);
int sceNpTrophyUnlockTrophy(int context, int handle, int id, int* platinumId);
int sceNpTrophyGetTrophyUnlockState(int context, int handle, SceNpTrophyFlagArray* flags, uint32_t* count);
}

static const char COMM_ID[12] = "SNAP00002";
static const uint8_t COMM_SIGN[160] = {0xb9, 0xdd, 0xe1, 0x3b, 0x01, 0x00};  // not checked under NoTrpDrm
constexpr int ALREADY_UNLOCKED = (int)0x8055160F;

static bool ok(const char* what, int result) {
    if (result < 0) fprintf(stderr, "[trophy] none: %s 0x%08X\n", what, (unsigned)result);
    return result >= 0;
}

void start_trophies() {
    SceIoStat st;
    int context = -1, handle = -1;
    if (!ok("no pack", sceIoGetstat("app0:sce_sys/trophy/SNAP00002_00/TROPHY.TRP", &st)) ||
        !ok("module", sceSysmoduleLoadModule(SCE_SYSMODULE_NP_TROPHY)) ||
        !ok("init", sceNpTrophyInit(nullptr)) ||
        !ok("context (NoTrpDrm missing?)", sceNpTrophyCreateContext(&context, COMM_ID, COMM_SIGN, 0))) return;

    SceCommonDialogConfigParam config;
    sceCommonDialogConfigParamInit(&config);
    sceCommonDialogSetConfigParam(&config);
    SceNpTrophySetupDialogParam setup{};
    _sceCommonDialogSetMagicNumber(&setup.commonParam);
    setup.sdkVersion = PSP2_SDK_VERSION;
    setup.context = context;
    if (!ok("dialog", sceNpTrophySetupDialogInit(&setup))) return;
    while (sceNpTrophySetupDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING) {
        glClear(GL_COLOR_BUFFER_BIT);
        vglSwapBuffers(GL_TRUE);
    }
    sceNpTrophySetupDialogTerm();

    SceNpTrophyFlagArray flags{};
    uint32_t count = 0;
    if (!ok("handle", sceNpTrophyCreateHandle(&handle)) ||
        !ok("state (NoTrpDrm missing?)", sceNpTrophyGetTrophyUnlockState(context, handle, &flags, &count))) return;
    const uint64_t unlocked = flags.bits[0] | (uint64_t)flags.bits[1] << 32;
    fprintf(stderr, "[trophy] %u in the pack, unlocked %016llX\n", (unsigned)count, (unsigned long long)unlocked);

    // Unlocking writes to the system's files: the game must not wait for it. A refused one is tried again at the next start.
    std::thread([=, done = unlocked]() mutable {
        for (;; sceKernelDelayThread(500 * 1000)) {
            const uint64_t wanted = snap::achievements_got & ~done;
            for (int n = 0; n < snap::achievements::COUNT; n++) {
                if (!(wanted >> n & 1)) continue;
                int platinum = -1;
                const int result = sceNpTrophyUnlockTrophy(context, handle, n, &platinum);
                if (result != ALREADY_UNLOCKED) fprintf(stderr, "[trophy] %d: 0x%08X\n", n, (unsigned)result);
                done |= snap::achievements::bit(n);
            }
        }
    }).detach();
}
