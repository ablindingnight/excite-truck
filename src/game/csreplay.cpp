// Replay playback flags (0x801CEFAC-0x801CF080): whether replays are enabled and whether one is playing.
// Names are guesses apart from the debug messages.
// CSReplayStartReplayPlayback / CSReplayEndReplayPlayback are named from its messages.
// Talks to: recordmgr.
#include "game/common.h"
#include "game/moduletag.h"

extern "C" {
void DebugPrint(const char* fmt, ...);  // debug print
void UnlockRaceResults(void);
void LockRaceResults(void);
}

u8 gReplayRecording = 1;
u8 gReplayPlaying;
u8 lbl_8055E8A1;

extern "C" {

void InitReplayFlags(void) {
    gReplayRecording = 1;
    gReplayPlaying = 0;
    lbl_8055E8A1 = 1;
}

void ClearReplayFlags(void) {
    gReplayRecording = 0;
    gReplayPlaying = 0;
}

void SetReplayRecording(u8 on) {
    gReplayRecording = on;
    if (on) {
        UnlockRaceResults();
    } else {
        LockRaceResults();
    }
}

void StartReplayPlayback(void) {
    DebugPrint("CSReplayStartReplayPlayback");
    gReplayPlaying = 1;
}

void EndReplayPlayback(void) {
    DebugPrint("CSReplayEndReplayPlayback");
    gReplayPlaying = 0;
}

int IsReplayRecording(void) { return gReplayRecording != 0; }

int IsReplayPlaying(void) { return gReplayPlaying != 0; }

}  // extern "C"
