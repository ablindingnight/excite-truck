#ifndef GAME_ESCAPE_H
#define GAME_ESCAPE_H
// escape.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

int IsEscapeMenuActive(void);

int CheckForMissingController(void);
void DrawEscapeMenu(void);
void EnterEscapeMenu(void);
void FreeEscapeMenu(void);
int HandleEscapeMenuKey(int key);
void InitEscapeMenu(void);
void LeaveEscapeMenu(void);
void OpenEscapeMenu(int(*callback)(int), void(*draw)(void), int item);
void ShowMissingControllerMenu(int(*callback)(int), void(*draw)(void), int item);
void UpdateMissingController(void);

#endif
