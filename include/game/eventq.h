#ifndef GAME_EVENTQ_H
#define GAME_EVENTQ_H
// eventq.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

// The queued pointer event read by windows, the overlay editor and terrain tools.
struct CursorState {
    s32 op;  // offset 0x0
    s32 x;   // offset 0x4
    s32 y;   // offset 0x8
    u32 flags;  // offset 0xC
    s32 w10;    // offset 0x10
};

#ifdef __cplusplus
extern "C" {
#endif

int PollQueuedEvent(CursorState* out);

void GetMouseState(s32* mouse_x, s32* mouse_y, s32* buttons);

void ResetEventQueue(void);

#ifdef __cplusplus
}
#endif

#endif
