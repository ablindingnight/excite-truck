// Camera script recording and playback: records camera frames per tick,
// replays them by interpolation, and drives screenshot "movie" capture over a tick range.
// Talks to: camframe, gx (screenshots), cammgr.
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

// Unused without debug recordings. Would index the previous sample for spacing or the final one for movie end.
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

// Passes gPhysicsFrame to DebugPrint and clears gCamScriptRecording, gCameraMovieRunning and gScriptMovieArmed.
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

// Camera mode 0x19: blends cam's pose and fov between the script nodes around gPhysicsFrame (identity and 90 degrees
// with fewer than two); while the movie runs, takes a screenshot every second frame up to its end frame.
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

// RunDebugReplay arms the movie unless a camera script is recording.
// Camera interpolation can start it during the ten-frame window.
void StartMovieRecording(const char* name) {
    if (gCamScriptRecording) {
        DebugPrint("script: can't make a movie while recording!");
        return;
    }
    SafeStrCopy(gScriptMovieName, name, sizeof(gScriptMovieName));
    gScriptMovieArmed = 1;
    gCameraMovieRunning = 0;
}

// Clears running and armed, keeping the frame limits and force flag. The replay pad map lacks the '+' shortcut.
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

// Returns 1 in camera mode 25 when armed before gScriptMovieStartFrame.
// Otherwise returns 0 while the movie runs or gFreezeRequested when it does not.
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

// Rounds seconds to the start frame without arming playback. The replay pad map lacks the '1' shortcut.
void SetScriptMovieStart(f32 sec) {
    f32 t = sec / kFrameTime;
    gScriptMovieStartFrame = Round(t);
}

// Rounds seconds to the inclusive end frame for even offsets from start. The replay pad map lacks the '2' shortcut.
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
