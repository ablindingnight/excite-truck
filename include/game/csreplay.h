#ifndef GAME_CSREPLAY_H
#define GAME_CSREPLAY_H
// csreplay.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

int IsReplayPlaying(void);
int IsReplayRecording(void);

#ifdef __cplusplus
}
#endif

extern "C" void SetReplayRecording(u8 on);


#ifdef __cplusplus
extern "C" {
#endif
void ClearReplayFlags(void);
void EndReplayPlayback(void);
void InitReplayFlags(void);
void StartReplayPlayback(void);
#ifdef __cplusplus
}
#endif

#endif
