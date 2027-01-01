// Keeps the player's recorded controls and race results intact for View Replay.
// Race setup turns recording on and playback off. Restarting a live race starts a fresh recording.
// View Replay stops recording and protects results and lap times from resets. Playback then starts
// with the recorded controls and the same starting values for random events.
// At the last recorded frame the game requests a pause. Unless the player is leaving, the replay starts
// over from the beginning when it reaches that frame or the event has stayed complete for over four seconds.
// After a manual or automatic restart, the game waits more than two seconds before allowing another
// automatic restart. On entry to View Replay the game counts two seconds as already elapsed.
// Leaving View Replay ends playback, unlocks results and turns recording on. The physics reset that follows
// protects results and lap times again. Race cleanup turns recording and playback off.
// Talks to: replay, phystask, playcar, recordmgr, physics, carbody, stunts, cartags, racerslot.
#include "game/common.h"
#include "game/csreplay.h"
#include "game/recordmgr.h"
#include "game/log.h"
#include "game/moduletag.h"


u8 gReplayRecording = 1;
u8 gReplayPlaying;
u8 lbl_8055E8A1;  // written, never read

// Enables recording and stops playback. This step leaves the protection on race results unchanged.
void InitReplayFlags(void) {
    gReplayRecording = 1;
    gReplayPlaying = 0;
    lbl_8055E8A1 = 1;
}

// Stops recording and playback. This step leaves the protection on race results unchanged.
void ClearReplayFlags(void) {
    gReplayRecording = 0;
    gReplayPlaying = 0;
}

// Entering View Replay stops recording and protects the results from a reset. Leaving reverses both changes.
void SetReplayRecording(u8 on) {
    gReplayRecording = on;
    if (on) {
        UnlockRaceResults();
    } else {
        LockRaceResults();
    }
}

// Marks playback as active. Recording has already stopped.
void StartReplayPlayback(void) {
    DebugPrint("CSReplayStartReplayPlayback");
    gReplayPlaying = 1;
}

// Marks playback as over. Recording stays off until the replay screen closes.
void EndReplayPlayback(void) {
    DebugPrint("CSReplayEndReplayPlayback");
    gReplayPlaying = 0;
}

// Tells the game whether to record live controls, including when starting a fresh attempt.
int IsReplayRecording(void) { return gReplayRecording != 0; }

// Reports race playback even while paused. The separate playback of physics snapshots stays off.
int IsReplayPlaying(void) { return gReplayPlaying != 0; }
