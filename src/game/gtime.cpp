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
UnkStatic7F lbl_8055F090;
s32 lbl_8055F094;  // base tick
s32 lbl_8055F098;  // previous tick
s32 lbl_8055F09C;  // current tick
u8 lbl_8055F0A0;   // paused

extern "C" {

void ResetGTime(void);
void UpdateGlobalTime(void);

void CheckTimePrecisionReset(void) {
    if (lbl_8055F09C - lbl_8055F094 > 10000000) {
        DebugPrint("gTime: auto-reset, running out of float precision");
        ResetGTime();
    }
}

f32 CalculateTimeDelta(void) { return (f32)(lbl_8055F09C - lbl_8055F094) / 1000.0f; }

void ResetGTime(void) {
    lbl_8055F094 = GetMilliseconds();
    UpdateGlobalTime();
}

void fn_80236600(void) { lbl_8055F0A0 = 1; }

void ResumeGameTime(void) {
    lbl_8055BA00 = 0;
    if (lbl_8055F0A0) {
        s32 d = GetMilliseconds() - lbl_8055F09C;
        d = d + lbl_8055F094 - 16;
        lbl_8055F094 = d > 1 ? d : 1;
        lbl_8055F0A0 = 0;
    }
    UpdateGlobalTime();
}

void UpdateGlobalTime(void) {
    if (!lbl_8055F0A0) {
        CheckTimePrecisionReset();
        s32 now = GetMilliseconds();
        if (IsHomeButtonActive()) {
            lbl_8055F094 += now - lbl_8055F09C;
        }
        lbl_8055F098 = now;
        lbl_8055F09C = now;
    }
}

}  // extern "C"
