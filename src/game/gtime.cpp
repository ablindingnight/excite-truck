// Global game time (0x80236550-0x80236728): tick bookkeeping with pause/resume, a seconds accessor and an
// auto-reset before the float conversion loses precision. Names are guesses apart from the message.
#include "game/common.h"

extern "C" {
void DebugPrint(const char* fmt, ...);  // debug print
s32 GetMilliseconds(void);                   // ticks
int IsHomeButtonActive(void);
}

u8 lbl_8055BA00 = 1;
ModuleTag lbl_8055F088;
static UnkStatic123 lbl_80498638;
u32 lbl_8055F090 = ARGB(0x7F, 0, 0, 0);
s32 gTimeBase;  // base tick
s32 lbl_8055F098;  // previous tick
s32 gTimeNow;  // current tick
u8 lbl_8055F0A0;   // paused

extern "C" {

void ResetGTime(void);
void UpdateGlobalTime(void);

void CheckTimePrecisionReset(void) {
    if (gTimeNow - gTimeBase > 10000000) {
        DebugPrint("gTime: auto-reset, running out of float precision");
        ResetGTime();
    }
}

f32 CalculateTimeDelta(void) { return (f32)(gTimeNow - gTimeBase) / 1000.0f; }

void ResetGTime(void) {
    gTimeBase = GetMilliseconds();
    UpdateGlobalTime();
}

void fn_80236600(void) { lbl_8055F0A0 = 1; }

void ResumeGameTime(void) {
    lbl_8055BA00 = 0;
    if (lbl_8055F0A0) {
        s32 d = GetMilliseconds() - gTimeNow;
        d = d + gTimeBase - 16;
        gTimeBase = d > 1 ? d : 1;
        lbl_8055F0A0 = 0;
    }
    UpdateGlobalTime();
}

void UpdateGlobalTime(void) {
    if (!lbl_8055F0A0) {
        CheckTimePrecisionReset();
        s32 now = GetMilliseconds();
        if (IsHomeButtonActive()) {
            gTimeBase += now - gTimeNow;
        }
        lbl_8055F098 = now;
        gTimeNow = now;
    }
}

}  // extern "C"
