#ifndef GAME_TUTORIAL_H
#define GAME_TUTORIAL_H
// tutorial.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

int IsTutorialTaskActive(void);
int IsTutorialDone(void);
void TutorialEvent(int a, int b, int c);

#ifdef __cplusplus
}
#endif

#endif
