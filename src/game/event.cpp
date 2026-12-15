// World event dispatch (0x801EEFC8-0x801EF190, "world/event.cpp"): up to four handlers per event type;
// queued events are copied out and handed to every handler, which returns the event's payload size.
// Names are guesses apart from the messages.
// Main functions: RegisterEventHandler, DispatchEventQueue. Effects such as sparks, fire and fences
// register handlers; world is the caller.
#include <string.h>
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"


typedef int (*EventHandler)(void* ev);

struct EventQueue {
    s32 size;     // offset 0x0
    u8 data[1];   // offset 0x4
};

static EventHandler gEventHandlers[18][4];

extern "C" {

void ClearEventHandlers(void) { memset(gEventHandlers, 0, sizeof(gEventHandlers)); }

void RegisterEventHandler(EventHandler h, u8 type) {
    for (int i = 0; i < 4; i++) {
        if (gEventHandlers[type][i] == 0) {
            gEventHandlers[type][i] = h;
            return;
        }
    }
}

void EventUnInstallHandler(EventHandler h) {
    int found = 0;
    int t;
    for (t = 0; t < 18; t++) {
        for (int i = 0; i < 4; i++) {
            if (gEventHandlers[t][i] == h) {
                gEventHandlers[t][i] = 0;
                found = 1;
                goto done;
            }
        }
    }
done:
    if (!found) {
        GamePanic("EventUnInstallHandler: Can't find handler!");
    }
}

void DispatchEventQueue(EventQueue* q) {
    EventHandler* handler;
    u8* payload;
    int pos = 0;
    while (pos < q->size) {
        u8* ev = &q->data[pos];
        handler = gEventHandlers[(s8)ev[0]];
        payload = ev + 1;
        int len = -1;
        for (u32 i = 0; i < 4; i++, handler++) {
            if (*handler) {
                u8 buf[0x400];
                memcpy(buf, payload, 0x400);
                len = (*handler)(buf);
            }
        }
        if (len != -1) {
            pos += len + 1;
        } else {
            GamePanic("world/event.cpp: No handler for evt type %d", *((u8*)q + pos + 4));
            break;
        }
    }
}

void EventEndWorld(void) {}

}  // extern "C"
