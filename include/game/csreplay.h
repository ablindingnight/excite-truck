#ifndef GAME_CSREPLAY_H
#define GAME_CSREPLAY_H
// csreplay.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void InitReplayFlags(void);
void ClearReplayFlags(void);
void SetReplayRecording(u8 on);
void StartReplayPlayback(void);
void EndReplayPlayback(void);
int IsReplayRecording(void);
int IsReplayPlaying(void);
}

#endif
