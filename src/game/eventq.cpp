// Event queue: a 16-entry ring of 0x14-byte events filled elsewhere (the producers were stripped)
// and drained here. Called by: blimpcam, inputbind, mmain, ovlayout, tedash, uiapi.
#include "game/common.h"
#include "game/sysupdate.h"
#include "game/eventq.h"
#include "game/moduletag.h"



CursorState gEventQueue[16];
s32 gEventQueueHead;  // head
s32 gEventQueueTail;  // tail
s32 gMouseX;
s32 gMouseY;
s32 gMouseButtons;

int PopQueuedEvent(CursorState* out);

// Calls KeepSystemAlive and resets both indices. No producer fills the queue in this build.
void ResetEventQueue(void) {
    KeepSystemAlive();
    gEventQueueTail = 0;
    gEventQueueHead = 0;
}

// Calls KeepSystemAlive, then returns 0 without touching out. Nothing fills the cursor event queue.
int PollQueuedEvent(CursorState* out) {
    KeepSystemAlive();
    return PopQueuedEvent(out);
}

// Copies the mouse coordinates and buttons without consuming an event. All three stay zero in this build.
void GetMouseState(s32* mouse_x, s32* mouse_y, s32* buttons) {
    *mouse_x = gMouseX;
    *mouse_y = gMouseY;
    *buttons = gMouseButtons;
}

// Always reports an empty cursor queue. Reset zeroes both indices and nothing advances the tail.
int IsEventQueueEmpty(void) { return gEventQueueHead == gEventQueueTail; }

// PollQueuedEvent reads the queue head and advances it modulo 16 only when an event is available.
int PopQueuedEvent(CursorState* out) {
    if (!IsEventQueueEmpty()) {
        *out = gEventQueue[gEventQueueHead];
        gEventQueueHead = (gEventQueueHead + 1) % 16;
        return 1;
    }
    return 0;
}
