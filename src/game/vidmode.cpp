// Video setup uses the third of seven presets for a 640 by 480 drawing area at 16 bits per pixel.
// That gives 1,280 bytes per row. The same preset supplies the default canvas format.
// Unused: of the six remaining presets, the first two would give zero width and height.
// Talks to: vidsetup.
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/vidsetup.h"
#include "game/vidmode.h"

// DUMP_DATA gVideoModes {s32,s32,s32,u8,s32,u32}
VideoModeInfo gVideoModes[7] = {
#include "dumpdata/gVideoModes.inc"
};

// Return the requested preset. Unused: a request outside the seven presets would stop the game.
VideoModeInfo* VidGetVideoModeInfo(int mode) {
    if (mode >= 0 && mode < 7) {
        return &gVideoModes[mode];
    }
    GamePanic("VidGetVideoModeInfo(%d): Unknown video mode", mode);
    return 0;
}
