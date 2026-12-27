// Replay playback flags: whether replays are enabled and whether one is playing.
// CSReplayStartReplayPlayback / CSReplayEndReplayPlayback are named from its messages.
// Talks to: recordmgr.
#include "game/common.h"
#include "game/csreplay.h"
#include "game/recordmgr.h"
#include "game/log.h"
#include "game/moduletag.h"


u8 gReplayRecording = 1;
u8 gReplayPlaying;
u8 lbl_8055E8A1;  // written, never read

void InitReplayFlags(void) {
    gReplayRecording = 1;
    gReplayPlaying = 0;
    lbl_8055E8A1 = 1;
}

void ClearReplayFlags(void) {
    gReplayRecording = 0;
    gReplayPlaying = 0;
}

// RunReplay locks race results when it turns recording off and unlocks them when it turns recording on.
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
