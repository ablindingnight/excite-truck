#ifndef GAME_CSREPLAY_H
#define GAME_CSREPLAY_H
// Keeps track of recording and playback separately for race replays.
#include "game/common.h"

void InitReplayFlags(void);
void ClearReplayFlags(void);
void SetReplayRecording(u8 on);
void StartReplayPlayback(void);
void EndReplayPlayback(void);
int IsReplayRecording(void);
int IsReplayPlaying(void);

#endif
