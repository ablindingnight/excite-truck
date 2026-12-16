// Camera script recording and playback.
#ifndef GAME_CSCRIPT_H
#define GAME_CSCRIPT_H

#include "game/common.h"

struct CamRec;

extern "C" {
void InitializeScriptNodeVariables(void);
void FreeCameraScript(void);
void StartRecordingOnTick(void);
void EndRecordingOnTick(void);
int IsScriptRecording(void);
void PushScriptCamNode(const CamRec* cam);
void InterpolateCameraAnimation(CamRec* cam);
void StartMovieRecording(const char* name);
void CancelScriptMovie(void);
int IsScriptMovieRunning(void);
int UseScriptMovieTickRate(void);
int ShouldFastForwardScriptPhysics(void);
void SetFreezeRequested(u8 v);
void SetForceCameraMovie(u8 v);
void SetScriptMovieStart(f32 sec);
void SetMovieEndFrame(f32 sec);
int GetScriptMovieRange(f32* start, f32* end);
}

#endif
