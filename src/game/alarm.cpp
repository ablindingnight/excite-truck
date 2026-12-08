// Alarm events (0x801B8B84-0x801B8CC0): a queue of up to 64 timed callbacks, sorted by due time, fired from
// the game loop. Names are guesses apart from the "alarm_event" allocation tag.
#include "game/common.h"

void* operator new[](size_t size, const char* tag);

struct AlarmEvent {
    s32 time;                         // offset 0x0
    void (*fn)(s32 a, s32 b, s32 c);  // offset 0x4
    s32 a;                            // offset 0x8
    s32 b;                            // offset 0xC
    s32 c;                            // offset 0x10
};

extern s32 gPhysicsFrame;  // current tick

ModuleTag lbl_8055E758;
AlarmEvent* gAlarmEvents;
s32 lbl_8055E764;

extern "C" {

void InitializeAlarmEvents(void) {
    gAlarmEvents = new ("alarm_event") AlarmEvent[64];
    lbl_8055E764 = 0;
}

void FreeAlarmEvents(void) {
    delete[] gAlarmEvents;
    gAlarmEvents = 0;
}

void ClearAlarmEvents(void) { lbl_8055E764 = 0; }

void ProcessAlarmEvents(void) {
    s32 now = gPhysicsFrame;
    while (lbl_8055E764 > 0) {
        AlarmEvent* e = gAlarmEvents;
        if (now < e->time) {
            break;
        }
        e->fn(e->a, e->b, e->c);
        lbl_8055E764--;
        for (int i = 0; i < lbl_8055E764; i++) {
            gAlarmEvents[i] = gAlarmEvents[i + 1];
        }
    }
}

}  // extern "C"
