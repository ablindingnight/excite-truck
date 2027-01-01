// Camera scripts in Excite Race, Challenge, Versus and Tutorial. Camera setup allocates two samples per race.
// UpdateCameraMode offers a pose, field of view and physics tick on every call. Only debug recording keeps any.
// Normal replays use recorded driving inputs (replay.cpp). The debug replay starts camera recording and requests
// one tick per physics update. It needs a race 'T' still queued at replay entry. The replay pad map has no 'T'.
// The first sample must land by tick 10, the second at least two ticks later. Leaving clears the forced tick rate
// but leaves recording set. A physics reset alone keeps the script. Camera setup clears it for a new race.
// Unused: script playback (camera 25), movie capture, clip setting and fast-forward. The pad maps lack the
// debug keys for preview, recording a movie, setting the endpoints and freezing, so no screenshot is ever taken.
// Talks to: cammgr, replay, phystask, camblend, gx.
#include <math.h>
#include "game/cscript.h"
#include "game/cammgr.h"
#include "game/gx.h"
#include "game/mem.h"
#include "game/physics.h"
#include "game/common.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/camblend.h"
#include "game/camrec.h"
#include "macros.h"
#include "game/strcopy.h"
#include "game/floatops.h"
#include "game/mathutil.h"
#include "game/round.h"



struct ScriptNode {
    // Leaves both camera script slots unfilled. Only the debug replay starts recording tick, pose and FOV (see
    // IsScriptRecording for how it can open).
    ScriptNode(void) {}
    // The recorded camera pose (CamRec::pose), a matrix, not a frame number.
    ValMatrix frame;  // offset 0x0
    // Field of view in radians, copied with the pose.
    f32 fov;         // offset 0x30
    // gPhysicsFrame at which the pose was recorded.
    s32 tick;        // offset 0x34
};



ScriptNode* gScriptCamNodes;  // nodes
s32 gScriptCamNodeCount;          // node count
u8 gCamScriptRecording;           // recording
u8 gScriptMovieArmed;           // movie armed
u8 gCameraMovieRunning;           // movie running
u8 gForceCameraMovie;
s32 gScriptMovieEndFrame;  // movie end tick
s32 gScriptMovieStartFrame;  // movie start tick
s32 gCamScriptLastTick;  // last captured tick
u8 gFreezeRequested;
u8 gCamScriptNodesWarned;          // out-of-nodes warned
char gScriptMovieName[0x100];  // movie name

// Checks spacing against the first sample during debug recording. The movie end check is unused.
static inline ScriptNode* NodeAt(int i) { return &gScriptCamNodes[i]; }


// Clears the camera-script recording, freeze and movie flags (end frame -1, not the start frame) and allocates
// gScriptCamNodes with room for 2 nodes (InitializeCameraManager calls it).
void InitializeScriptNodeVariables(void) {
    gScriptCamNodeCount = 0;
    gFreezeRequested = 0;
    gForceCameraMovie = 0;
    gCameraMovieRunning = 0;
    gScriptMovieArmed = 0;
    gScriptMovieEndFrame = -1;
    gCamScriptLastTick = -1;
    gCamScriptRecording = 0;
    gScriptCamNodes = new ("cscript_node") ScriptNode[2];
}

// Deletes the script camera nodes and clears their pointer and count.
void FreeCameraScript(void) {
    delete[] gScriptCamNodes;
    gScriptCamNodes = 0;
    gScriptCamNodeCount = 0;
}

// RunDebugReplay starts a fresh camera script here. The node count,
// movie flags and frame limits all reset.
void StartRecordingOnTick(void) {
    gCamScriptRecording = 1;
    gScriptCamNodeCount = 0;
    gCameraMovieRunning = 0;
    gScriptMovieArmed = 0;
    DebugPrint("script: begin recording on tick %d", gPhysicsFrame);
    gScriptMovieEndFrame = -1;
    gScriptMovieStartFrame = -1;
}

// Unused: the preview and capture keys would end recording and clear both movie flags.
void EndRecordingOnTick(void) {
    DebugPrint("script: end recording on tick %d", gPhysicsFrame);
    gCamScriptRecording = 0;
    gCameraMovieRunning = 0;
    gScriptMovieArmed = 0;
}

// Debug replay only (RunDebugReplay). No button opens it in a replay (the menu keys lack 'T'), but a 'T' from the
// race's game keys, still queued when the race ends, can. Selects the recording indicator or clip labels.
int IsScriptRecording(void) { return gCamScriptRecording; }

// UpdateCameraMode records at most two camera poses and fields of view with their ticks. The first must be
// recorded by tick 10 and the second at least two ticks later. Outside recording or when full, the first such
// call sets gCamScriptNodesWarned and calls DebugPrint, which produces no output.
void PushScriptCamNode(const CamRec* cam) {
    if (gCamScriptRecording && gScriptCamNodeCount == 0 && gPhysicsFrame > 10) {
        return;
    }
    if (gCamScriptRecording && gScriptCamNodeCount < 2) {
        ScriptNode* n;
        if (gScriptCamNodeCount != 0 && gPhysicsFrame - NodeAt(gScriptCamNodeCount - 1)->tick < 2) {
            return;
        }
        n = &gScriptCamNodes[gScriptCamNodeCount++];
        n->tick = gPhysicsFrame;
        n->frame = cam->pose;
        n->fov = cam->fov;
    } else if (!gCamScriptNodesWarned) {
        gCamScriptNodesWarned = 1;
        DebugPrint("%s", "script: out of nodes!");
    }
}

// Unused: camera 25 would blend two poses and fields of view (identity and 90 degrees with fewer samples).
// While running, the movie requests a screenshot at even tick offsets within the inclusive clip.
void InterpolateCameraAnimation(CamRec* cam) {
    int i;
    for (i = 0; i + 2 < gScriptCamNodeCount; i++) {
        if (gScriptCamNodes[i + 1].tick > gPhysicsFrame) {
            break;
        }
    }
    if (i >= 0 && i + 1 < gScriptCamNodeCount) {
        ScriptNode* from_node = &gScriptCamNodes[i];
        ScriptNode* to_node = &gScriptCamNodes[i + 1];
        f32 span = MAX((f32)(to_node->tick - from_node->tick), 0.001f);
        f32 t = (gPhysicsFrame - from_node->tick) / span;
        t = Clamp(t, 0.0f, 1.0f);
        InterpolateCameraMatrix(&cam->pose, &from_node->frame, &to_node->frame, t);
        cam->fov = Lerp(from_node->fov, to_node->fov, t);
        if (gScriptMovieArmed && !gCameraMovieRunning && gPhysicsFrame >= gScriptMovieStartFrame &&
            gPhysicsFrame < gScriptMovieStartFrame + 10) {
            gScriptMovieArmed = 0;
            gCameraMovieRunning = 1;
            gCamScriptLastTick = -1;
            DebugPrint("script: started movie (%d - %d)", gScriptMovieStartFrame, gScriptMovieEndFrame);
        } else if (gCameraMovieRunning && gPhysicsFrame > NodeAt(gScriptCamNodeCount - 1)->tick) {
            gCameraMovieRunning = 0;
            DebugPrint("script: stopped movie");
        }
        if (gCameraMovieRunning && gPhysicsFrame != gCamScriptLastTick) {
            int frame;
            gCamScriptLastTick = gPhysicsFrame;
            frame = gPhysicsFrame - gScriptMovieStartFrame;
            if (frame >= 0 && frame <= gScriptMovieEndFrame - gScriptMovieStartFrame &&
                gScriptMovieStartFrame <= gScriptMovieEndFrame && frame % 2 == 0) {
                char name[0x100];
                // The game's string has four more NUL bytes after it.
                DebugPrint("script: screenshot on tick %d / %d\0\0\0\0", frame,
                           gScriptMovieEndFrame - gScriptMovieStartFrame);
                SafeSprintf(name, sizeof(name), "sd:\\%s_%04d.baz", gScriptMovieName, frame / 2);
                SetScreenshotTiles(2, 2, 1);
                TakeScreenshot(name, 1);
            }
        }
    } else {
        cam->pose.Identity();
        cam->fov = DegToRad(90.0f);
    }
}

// Unused: key '0' would end recording and arm capture. With two samples, camera 25 could start capture from
// the clip's start tick through nine ticks later.
void StartMovieRecording(const char* name) {
    if (gCamScriptRecording) {
        DebugPrint("script: can't make a movie while recording!");
        return;
    }
    SafeStrCopy(gScriptMovieName, name, sizeof(gScriptMovieName));
    gScriptMovieArmed = 1;
    gCameraMovieRunning = 0;
}

// Unused: the '+' key would clear both movie flags. The remote's Plus sends Pause here.
void CancelScriptMovie(void) {
    gCameraMovieRunning = 0;
    gScriptMovieArmed = 0;
}

// Always false: only the debug replay's '0' key arms a camera movie, and no pad sends '0'. So prompts or results draw.
int IsScriptMovieRunning(void) { return gCameraMovieRunning; }

// Requests one physics tick when the camera movie is running or forced, unless an earlier override wins.
int UseScriptMovieTickRate(void) {
    return gCameraMovieRunning || gForceCameraMovie;
}

// Always returns zero. The Wii Remote cannot start movie capture or request a freeze, so this test
// never makes the game run ten physics steps at once.
// Unused: this would return 1 to advance ten steps if the first camera were playing a script with
// recording armed and the start frame still ahead. Otherwise it would return 0 during recording and,
// outside recording, 1 for a freeze request or 0 without one.
int ShouldFastForwardScriptPhysics(void) {
    if (GetCameraRec(0)->mode == 25 && gScriptMovieArmed && gPhysicsFrame < gScriptMovieStartFrame) {
        return 1;
    }
    return gCameraMovieRunning ? 0 : gFreezeRequested;
}

// Debug replay only (see IsScriptRecording), and there only with 0 (Pause): no pad sends 'F', its freeze key. A
// freeze request outside movie playback would let physics run ten ticks at once.
void SetFreezeRequested(u8 v) { gFreezeRequested = v; }

// Debug replay only (see IsScriptRecording): set at its start, cleared at its end. Requests one physics tick unless
// fast-forward wins, without starting a movie.
void SetForceCameraMovie(u8 v) { gForceCameraMovie = v; }

// Unused: key '1' would round seconds to the start tick without arming playback.
void SetScriptMovieStart(f32 sec) {
    f32 t = sec / kFrameTime;
    gScriptMovieStartFrame = Round(t);
}

// Unused: key '2' would round seconds to the inclusive end tick.
void SetMovieEndFrame(f32 sec) {
    f32 t = sec / kFrameTime;
    gScriptMovieEndFrame = Round(t);
}

// Gives the script movie's start and end frames as seconds (frames / 59.94); returns whether both are set and the end
// is not before the start.
int GetScriptMovieRange(f32* start, f32* end) {
    *start = kFrameTime * gScriptMovieStartFrame;
    *end = kFrameTime * gScriptMovieEndFrame;
    return gScriptMovieStartFrame >= 0 && gScriptMovieEndFrame >= gScriptMovieStartFrame;
}
