// Replay playback flags: whether replays are enabled and whether one is playing.
// StartReplayPlayback and EndReplayPlayback print their names with a CSReplay prefix.
// Talks to: recordmgr.
#include "game/common.h"
#include "game/csreplay.h"
#include "game/recordmgr.h"
#include "game/log.h"
#include "game/moduletag.h"


u8 gReplayRecording = 1;
u8 gReplayPlaying;
u8 lbl_8055E8A1;  // written, never read

// Enables replay recording and clears playback without changing the race result lock.
void InitReplayFlags(void) {
    gReplayRecording = 1;
    gReplayPlaying = 0;
    lbl_8055E8A1 = 1;
}

// Clears the recording and playback flags. Leaves the race results lock alone.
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

// Sets the replay playback flag without changing the recording flag.
void StartReplayPlayback(void) {
    DebugPrint("CSReplayStartReplayPlayback");
    gReplayPlaying = 1;
}

// Clears the replay playback flag without changing the recording flag.
void EndReplayPlayback(void) {
    DebugPrint("CSReplayEndReplayPlayback");
    gReplayPlaying = 0;
}

// Tests the race recording flag. RunReplay turns recording off on entry and back on when it leaves.
int IsReplayRecording(void) { return gReplayRecording != 0; }

// Tests race replay playback, independently of the unused physics packet playback flag.
int IsReplayPlaying(void) { return gReplayPlaying != 0; }
