#ifndef GAME_KEYBD_H
#define GAME_KEYBD_H
// keybd.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"
#include "game/joy.h"

#ifdef __cplusplus
extern "C" {
#endif

u32 GetLastKeyChannel(void);
int ReadKey(void);
int IsKeyWaiting(void);
void ClearKeyQueue(void);
int ReadKeyState(JoyStatus* out);
int IsKeyDown(int key);

#ifdef __cplusplus
}
#endif

extern "C" void QueueKey(int key);

#endif
