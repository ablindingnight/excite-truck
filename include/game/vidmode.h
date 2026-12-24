#ifndef GAME_VIDMODE_H
#define GAME_VIDMODE_H
// vidmode.cpp's functions that other files use, as it defines them.
#include "game/common.h"

struct VideoModeInfo;

VideoModeInfo* VidGetVideoModeInfo(int mode);

#endif
