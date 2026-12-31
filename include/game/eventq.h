#ifndef GAME_EVENTQ_H
#define GAME_EVENTQ_H
// eventq.cpp's functions that other files call, as it defines them.
#include "game/common.h"

// The queued pointer event read by windows, the overlay editor and terrain tools.
struct CursorState {
    // Unused: nothing is queued (tedash, mode 21, never runs). 0/1 press/release, 2/3 secondary, 6/7 scroll, 8 move.
    s32 op;  // offset 0x0
    // Unused: the cursor event queue is always empty, so no event sets it. Pointer x, screen pixels; readers scale it.
    s32 x;   // offset 0x4
    // Unused for the same reason as x. Pointer y, screen pixels; readers scale it to 480 rows.
    s32 y;   // offset 0x8
    // Cursor events have no producer here. Mask 1 would allow dragging or painting and mask 2 would hide the preview.
    u32 flags;  // offset 0xC
    // Copied with the cursor event. No game code reads or writes this word separately.
    s32 w10;    // offset 0x10
};

void ResetEventQueue(void);
int PollQueuedEvent(CursorState* out);
void GetMouseState(s32* mouse_x, s32* mouse_y, s32* buttons);

#endif
