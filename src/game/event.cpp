// World event dispatch ("world/event.cpp"): up to four handlers per event type;
// queued events are copied out and handed to every handler, which returns the event's payload size.
// Main functions: RegisterEventHandler, DispatchEventQueue. Effects such as sparks, fire and fences
// register handlers; world is the caller.
#include "game/event.h"
#include <string.h>
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"



;

static EventHandler gEventHandlers[18][4];

// Clears all four handler slots for each of the 18 world event types before registration.
void ClearEventHandlers(void) { memset(gEventHandlers, 0, sizeof(gEventHandlers)); }

// Adds a handler for the event type; each type has room for 4, and a fifth is silently dropped.
void RegisterEventHandler(EventHandler h, u8 type) {
    for (int i = 0; i < 4; i++) {
        if (gEventHandlers[type][i] == 0) {
            gEventHandlers[type][i] = h;
            return;
        }
    }
}

// Removes the handler from the first type that has it; not finding it is a fatal error.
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
done:  // also reached from inside both loops, once the handler is removed
    if (!found) {
        GamePanic("EventUnInstallHandler: Can't find handler!");
    }
}

// Walks the queue: each event is a type byte followed by its payload. Every handler of that type gets its own copy of
// 0x400 bytes starting at the payload, and the last handler's return value is the payload size; a return of -1 (no
// handler) is a fatal error.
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
                memcpy(buf, payload, sizeof(buf));
                len = (*handler)(buf);
            }
        }
        if (len != -1) {
            pos += len + 1;
        } else {
            GamePanic("world/event.cpp: No handler for evt type %d", ((u8*)q->data)[pos]);
            break;
        }
    }
}

// Leaves the event handlers intact at world shutdown, between physics teardown and camera cleanup.
void EventEndWorld(void) {}
