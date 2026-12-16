#ifndef GAME_TUTORIAL_H
#define GAME_TUTORIAL_H

struct EventInfo;
// tutorial.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

int IsTutorialTaskActive(void);
void TutorialEvent(int a, int b, int c);

EventInfo* FindTutorialEvent(int n);
int IsTutorialDone(void);
#ifdef __cplusplus
}
#endif

#endif
