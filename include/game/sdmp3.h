// MP3 track requests, playback state, and volume.
#ifndef GAME_SDMP3_H
#define GAME_SDMP3_H

#include "game/common.h"

extern "C" {
void InitializeMp3Audio(void);
void Mp3Shutdown(void);
s32 GetMp3TrackCount(void);
const char* GetMp3TrackName(int i);
void RequestMp3Track(s32 i);
s32 GetRequestedMp3Track(void);
void ClearMp3TrackRequest(void);
void EnableMp3(void);
void DisableMp3(void);
void SetMp3Volume(f32 vol);
void RequestMp3Abort(void);
void WaitForMp3TrackAbort(void);
void LoadMp3Resource(int slot, const char* name);
}

#endif
