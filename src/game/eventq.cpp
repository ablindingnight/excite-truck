// Event queue (0x80127A24-0x80127B5C): a 16-entry ring of 0x14-byte events filled elsewhere (the
// producers were stripped) and drained here. Names are guesses.
#include "game/common.h"
#include "game/unk_80127398.h"
#include "game/eventq.h"
#include "game/moduletag.h"

struct QueuedEvent {
    s32 type;
    s32 a;
    s32 b;
    s32 c;
    s32 d;
};


QueuedEvent gEventQueue[16];
s32 gEventQueueHead;  // head
s32 gEventQueueTail;  // tail
s32 gMouseX;
s32 gMouseY;
s32 gMouseButtons;

extern "C" {

int PopQueuedEvent(QueuedEvent* out);

void ResetEventQueue(void) {
    KeepSystemAlive();
    gEventQueueTail = 0;
    gEventQueueHead = 0;
}

int PollQueuedEvent(QueuedEvent* out) {
    KeepSystemAlive();
    return PopQueuedEvent(out);
}

void GetMouseState(s32* mouse_x, s32* mouse_y, s32* buttons) {
    *mouse_x = gMouseX;
    *mouse_y = gMouseY;
    *buttons = gMouseButtons;
}

int IsEventQueueEmpty(void) { return gEventQueueHead == gEventQueueTail; }

int PopQueuedEvent(QueuedEvent* out) {
    if (!IsEventQueueEmpty()) {
        *out = gEventQueue[gEventQueueHead];
        gEventQueueHead = (gEventQueueHead + 1) % 16;
        return 1;
    }
    return 0;
}

}  // extern "C"
