// Video modes (0x802CE344-0x802CE3A4): the table of supported display modes and its lookup. Names are
// guesses apart from the message.
// VidGetVideoModeInfo is the lookup. Called from: vidsetup.
#include "game/common.h"
#include "game/moduletag.h"

extern "C" void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)

struct VideoModeInfo {
    s32 width;   // offset 0x0
    s32 height;  // offset 0x4
    s32 bpp;     // offset 0x8
    u32 flags;   // offset 0xC
    s32 index;   // offset 0x10
    u32 magic;   // offset 0x14
};

// DUMP_DATA gVideoModes {s32,s32,s32,u32,s32,u32}
VideoModeInfo gVideoModes[7] = {
#include "dumpdata/gVideoModes.inc"
};


extern "C" VideoModeInfo* VidGetVideoModeInfo(int mode) {
    if (mode >= 0 && mode < 7) {
        return &gVideoModes[mode];
    }
    GamePanic("VidGetVideoModeInfo(%d): Unknown video mode", mode);
    return 0;
}
