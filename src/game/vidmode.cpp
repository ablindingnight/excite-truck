// Video modes: the table of supported display modes and its lookup. Names are
// guesses apart from the message.
// VidGetVideoModeInfo is the lookup. Called from: vidsetup.
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/vidsetup.h"
#include "game/vidmode.h"

// DUMP_DATA gVideoModes {s32,s32,s32,u8,s32,u32}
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
