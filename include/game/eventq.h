#ifndef GAME_EVENTQ_H
#define GAME_EVENTQ_H
// eventq.cpp's functions that other files call, as it defines them.
#include "game/common.h"

// The queued pointer event read by windows, the overlay editor and terrain tools.
struct CursorState {
    s32 op;  // offset 0x0
    s32 x;   // offset 0x4
    s32 y;   // offset 0x8
    u32 flags;  // offset 0xC
    // Copied with the cursor event. No game code reads or writes this word separately.
    s32 w10;    // offset 0x10
};

void ResetEventQueue(void);
int PollQueuedEvent(CursorState* out);
void GetMouseState(s32* mouse_x, s32* mouse_y, s32* buttons);

#endif
