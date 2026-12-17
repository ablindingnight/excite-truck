#ifndef GAME_KEYBD_H
#define GAME_KEYBD_H
// keybd.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"
#include "game/joy.h"

extern "C" {
void KeyboardInit(void);
void ResetKeyboardChannel(void);
int ReadKey(void);
int IsKeyWaiting(void);
void ClearKeyQueue(void);
int ScanCodeToKey(int);
void QueueKey(int key);
int MatchKeySequence(const u16* seq);
int GetLastKeyChannel(void);
int IsKeyDown(int key);
int ReadKeyState(JoyStatus* out);
}

#endif
