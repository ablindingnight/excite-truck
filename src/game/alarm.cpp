// Alarm events: a queue of up to 64 timed callbacks, sorted by due time, fired once
// per physics tick from UpdatePhysicsTick (phystask.cpp).
// Main functions: InitializeAlarmEvents, ProcessAlarmEvents, FreeAlarmEvents.
#include "game/mem.h"
#include "game/physics.h"
#include "game/common.h"
#include "game/moduletag.h"
#include "game/alarm.h"


struct AlarmEvent {
    s32 time;                         // offset 0x0
    void (*fn)(s32 a, s32 b, s32 c);  // offset 0x4
    s32 a;                            // offset 0x8
    s32 b;                            // offset 0xC
    s32 c;                            // offset 0x10
};


AlarmEvent* gAlarmEvents;
s32 gAlarmEventCount;

void InitializeAlarmEvents(void) {
    gAlarmEvents = new ("alarm_event") AlarmEvent[64];
    gAlarmEventCount = 0;
}

void FreeAlarmEvents(void) {
    delete[] gAlarmEvents;
    gAlarmEvents = 0;
}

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
