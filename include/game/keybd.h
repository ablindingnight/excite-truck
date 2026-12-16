#ifndef GAME_KEYBD_H
#define GAME_KEYBD_H
// keybd.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"
#include "game/joy.h"

#ifdef __cplusplus
extern "C" {
#endif

int ReadKey(void);
int IsKeyWaiting(void);
void ClearKeyQueue(void);
int ReadKeyState(JoyStatus* out);
int IsKeyDown(int key);

#ifdef __cplusplus
}
#endif

extern "C" void QueueKey(int key);

#ifdef __cplusplus
extern "C" {
#endif
int GetLastKeyChannel(void);
int MatchKeySequence(const u16* seq);
int ScanCodeToKey(int);
#ifdef __cplusplus
}
#endif

#endif
