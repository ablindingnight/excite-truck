// Camera script recording and playback (0x80278214-0x802789A8): records camera frames per tick,
// replays them by interpolation, and drives screenshot "movie" capture over a tick range. Names
// are guesses apart from the messages and allocation tag.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/camblend.h"
#include "macros.h"
#include "game/strcopy.h"

extern "C" {
void DebugPrint(const char* fmt, ...);  // debug print
int SafeSprintf(char* buf, u32 size, const char* fmt, ...);  // snprintf
void SetScreenshotTiles(int a, int b, int c);
void TakeScreenshot(const char* name, int a);
}

void* operator new[](size_t size, const char* tag);

struct ScriptNode {
    ScriptNode(void) {}
    ValMatrix frame;  // offset 0x0
    f32 fov;         // offset 0x30
    s32 tick;        // offset 0x34
};

struct ScriptCam {
    u8 pad0[0x58];
    ValMatrix frame;  // offset 0x58
    u8 pad88[0xBC - 0x88];
    f32 fov;  // offset 0xBC
};

struct ScriptPlayer {
    u8 pad0[0x10];
    s32 mode;  // offset 0x10
};

extern "C" {
ScriptPlayer* GetCameraRec(int player);
}


#define ROUND(x) ((x) < 0.0f ? (x) - 0.5f : (x) + 0.5f)

extern s32 gPhysicsFrame;  // frame tick

ScriptNode* gScriptCamNodes;  // nodes
s32 gScriptCamNodeCount;          // node count
u8 gCamScriptRecording;           // recording
u8 gScriptMovieArmed;           // movie armed
u8 gCameraMovieRunning;           // movie running
u8 lbl_8055F5BB;
s32 gScriptMovieEndFrame;  // movie end tick
s32 gScriptMovieStartFrame;  // movie start tick
s32 gCamScriptLastTick;  // last captured tick
u8 gFreezeRequested;
u8 gCamScriptNodesWarned;          // out-of-nodes warned
char gScriptMovieName[0x100];  // movie name

static inline ScriptNode* NodeAt(int i) { return &gScriptCamNodes[i]; }

static inline ScriptNode* NodeAt(int i);

extern "C" {

void InitializeScriptNodeVariables(void) {
    gScriptCamNodeCount = 0;
    gFreezeRequested = 0;
    lbl_8055F5BB = 0;
    gCameraMovieRunning = 0;
    gScriptMovieArmed = 0;
    gScriptMovieEndFrame = -1;
    gCamScriptLastTick = -1;
    gCamScriptRecording = 0;
    gScriptCamNodes = new ("cscript_node") ScriptNode[2];
}

void FreeCameraScript(void) {
    delete[] gScriptCamNodes;
    gScriptCamNodes = 0;
    gScriptCamNodeCount = 0;
}

void StartRecordingOnTick(void) {
    gCamScriptRecording = 1;
    gScriptCamNodeCount = 0;
    gCameraMovieRunning = 0;
    gScriptMovieArmed = 0;
    DebugPrint("script: begin recording on tick %d", gPhysicsFrame);
    gScriptMovieEndFrame = -1;
    gScriptMovieStartFrame = -1;
}

void EndRecordingOnTick(void) {
    DebugPrint("script: end recording on tick %d", gPhysicsFrame);
    gCamScriptRecording = 0;
    gCameraMovieRunning = 0;
    gScriptMovieArmed = 0;
}

int IsScriptRecording(void) { return gCamScriptRecording; }

void PushScriptCamNode(const ScriptCam* cam) {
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
        n->frame = cam->frame;
        n->fov = cam->fov;
    } else if (!gCamScriptNodesWarned) {
        gCamScriptNodesWarned = 1;
        DebugPrint("%s", "script: out of nodes!");
    }
}

void InterpolateCameraAnimation(ScriptCam* cam) {
    int i;
    for (i = 0; i + 2 < gScriptCamNodeCount; i++) {
        if (gScriptCamNodes[i + 1].tick > gPhysicsFrame) {
            break;
        }
    }
    if (i >= 0 && i + 1 < gScriptCamNodeCount) {
        ScriptNode* a = &gScriptCamNodes[i];
        ScriptNode* b = &gScriptCamNodes[i + 1];
        f32 span = MAX((f32)(b->tick - a->tick), 0.001f);
        f32 t = (f32)(gPhysicsFrame - a->tick) / span;
        t = MIN(1.0f, t);
        t = MAX(t, 0.0f);
        InterpolateCameraMatrix((RMtx*)&cam->frame, (const RMtx*)&a->frame, (const RMtx*)&b->frame, t);
        cam->fov = a->fov + t * (b->fov - a->fov);
        if (gScriptMovieArmed && !gCameraMovieRunning && gPhysicsFrame >= gScriptMovieStartFrame && gPhysicsFrame < gScriptMovieStartFrame + 10) {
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
            if (frame >= 0 && frame <= gScriptMovieEndFrame - gScriptMovieStartFrame && gScriptMovieStartFrame <= gScriptMovieEndFrame && frame % 2 == 0) {
                char name[0x100];
                // The original literal is followed by four extra NUL bytes in .data (cause unknown).
                DebugPrint("script: screenshot on tick %d / %d\0\0\0\0", frame, gScriptMovieEndFrame - gScriptMovieStartFrame);
                SafeSprintf(name, sizeof(name), "sd:\\%s_%04d.baz", gScriptMovieName, frame / 2);
                SetScreenshotTiles(2, 2, 1);
                TakeScreenshot(name, 1);
            }
        }
    } else {
        cam->frame.basis.x.x = 1.0f;
        cam->frame.basis.x.y = 0.0f;
        cam->frame.basis.x.z = 0.0f;
        cam->frame.basis.y.x = 0.0f;
        cam->frame.basis.y.y = 1.0f;
        cam->frame.basis.y.z = 0.0f;
        cam->frame.basis.z.x = 0.0f;
        cam->frame.basis.z.y = 0.0f;
        cam->frame.basis.z.z = 1.0f;
        cam->frame.origin.x = 0.0f;
        cam->frame.origin.y = 0.0f;
        cam->frame.origin.z = 0.0f;
        cam->fov = 1.5707964f;
    }
}

void StartMovieRecording(const char* name) {
    if (gCamScriptRecording) {
        DebugPrint("script: can't make a movie while recording!");
        return;
    }
    SafeStrCopy(gScriptMovieName, name, sizeof(gScriptMovieName));
    gScriptMovieArmed = 1;
    gCameraMovieRunning = 0;
}

void CancelScriptMovie(void) {
    gCameraMovieRunning = 0;
    gScriptMovieArmed = 0;
}

int IsScriptMovieRunning(void) { return gCameraMovieRunning; }

int fn_802787FC(void) {
    int r = 0;
    if (gCameraMovieRunning || lbl_8055F5BB) {
        r = 1;
    }
    return r;
}

int fn_80278820(void) {
    if (GetCameraRec(0)->mode == 25 && gScriptMovieArmed && gPhysicsFrame < gScriptMovieStartFrame) {
        return 1;
    }
    return gCameraMovieRunning ? 0 : gFreezeRequested;
}

void SetFreezeRequested(u8 v) { gFreezeRequested = v; }

void fn_80278894(u8 v) { lbl_8055F5BB = v; }

void SetScriptMovieStart(f32 sec) {
    f32 t = sec / 0.016683351f;
    gScriptMovieStartFrame = ROUND(t);
}

void SetMovieEndFrame(f32 sec) {
    f32 t = sec / 0.016683351f;
    gScriptMovieEndFrame = ROUND(t);
}

int GetScriptMovieRange(f32* start, f32* end) {
    int ok = 0;
    *start = 0.016683351f * gScriptMovieStartFrame;
    *end = 0.016683351f * gScriptMovieEndFrame;
    if (gScriptMovieStartFrame >= 0 && gScriptMovieEndFrame >= gScriptMovieStartFrame) {
        ok = 1;
    }
    return ok;
}

}  // extern "C"
