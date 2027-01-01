// Menu windows check for mouse input, but the mouse stays at (0, 0) with no buttons down. Nothing adds
// events to the circular queue, which has room for 16 events of 20 bytes each. The menu checks for a key
// after checking the mouse and reads controllers separately while a window is active.
// The game resets the queue on entering the front end and on opening a menu window.
// Before a reset or a mouse event check, the game waits for the HOME Menu to close if the player opened
// HOME while neither the menus nor the race world were active. The game then runs background tasks if
// more than 16 milliseconds have passed since the last background update began.
// The mouse check returns no event and writes nothing to the space supplied for it.
// Talks to: mmain, uiapi, widgetwin, sysupdate, inputbind, blimpcam, ovlayout, tedash.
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

// Checks the HOME Menu and background tasks before returning both ends of the empty queue to the start.
void ResetEventQueue(void) {
    KeepSystemAlive();
    gEventQueueTail = 0;
    gEventQueueHead = 0;
}

// Checks the HOME Menu and background tasks, then returns zero without changing the caller's event.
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

// Returns zero because the queue is empty.
// Unused: with an event waiting, the game would copy the first event and return one for success.
// The next read would start one place farther along, wrapping back to the start after 16 places.
int PopQueuedEvent(CursorState* out) {
    if (!IsEventQueueEmpty()) {
        *out = gEventQueue[gEventQueueHead];
        gEventQueueHead = (gEventQueueHead + 1) % 16;
        return 1;
    }
    return 0;
}
