// Delivers physics messages and events to the camera and visual effects during races and replays.
// For example, a jump boost identifies the truck so the camera can start a zoom timer for that truck
// and its boost flames can linger.
// World setup clears the list of recipients. Each of the 18 kinds of message or event can have up to
// four recipients. Physics clears its messages at the start of each step but can collect events across
// several steps. Physics copies both lists into a report, then clears the events.
// Each list rejects a new entry if adding it would fill the list exactly or exceed its capacity.
// Each world update delivers the report's messages first, then its events. Each recipient gets a fresh copy.
// The last recipient of each entry tells the game how many bytes follow the byte that identifies the entry's kind.
// Talks to: world, phystask, cammgr, fire, sparks, fence, partemit, pgfx, stuntpart, trackobj, trail.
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

// For each recipient, copy 1,024 bytes starting just after the byte that identifies the kind of entry,
// even for a shorter entry. Find the next entry by counting that first byte plus the length reported
// by the last recipient. Stop the game if the entry has no recipients or the last recipient reports
// an error by returning -1.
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

// Runs but does nothing: world shutdown calls this after physics stops. The next world setup clears the list.
void EventEndWorld(void) {}
