// Alarm events: a queue of up to 64 timed callbacks, sorted by due time, fired once
// per physics tick from UpdatePhysicsTick (phystask.cpp).
// Main functions: InitializeAlarmEvents, ProcessAlarmEvents, FreeAlarmEvents.
#include "game/mem.h"
#include "game/physics.h"
#include "game/common.h"
#include "game/moduletag.h"
#include "game/alarm.h"


struct AlarmEvent {
    // Unused. No alarm is queued. ProcessAlarmEvents compares this deadline with the physics frame.
    s32 time;                         // offset 0x0
    // Callback, passed a, b and c. Nothing queues an alarm, so none is ever called.
    void (*fn)(s32 a, s32 b, s32 c);  // offset 0x4
    s32 a;                            // offset 0x8
    s32 b;                            // offset 0xC
    s32 c;                            // offset 0x10
};


AlarmEvent* gAlarmEvents;
s32 gAlarmEventCount;

// Allocates 64 alarm slots and clears the count. Nothing queues events, so the count stays zero.
void InitializeAlarmEvents(void) {
    gAlarmEvents = new ("alarm_event") AlarmEvent[64];
    gAlarmEventCount = 0;
}

// Deletes the alarm event array and nulls its pointer without resetting the event count.
void FreeAlarmEvents(void) {
    delete[] gAlarmEvents;
    gAlarmEvents = 0;
}

// Resets the count without freeing the 64 alarm slots. No code queues alarms.
void ClearAlarmEvents(void) { gAlarmEventCount = 0; }

// Calls and drops queued alarms from the front while their time (a gPhysicsFrame) has come; UpdatePhysicsTick calls
// it. Nothing in the game queues an alarm, so it never calls one.
void ProcessAlarmEvents(void) {
    s32 now = gPhysicsFrame;
    while (gAlarmEventCount > 0) {
        AlarmEvent* event = gAlarmEvents;
        if (now < event->time) {
            break;
        }
        event->fn(event->a, event->b, event->c);
        gAlarmEventCount--;
        for (int i = 0; i < gAlarmEventCount; i++) {
            gAlarmEvents[i] = gAlarmEvents[i + 1];
        }
    }
}
