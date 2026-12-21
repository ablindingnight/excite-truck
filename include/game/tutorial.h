#ifndef GAME_TUTORIAL_H
#define GAME_TUTORIAL_H

struct EventInfo;
// tutorial.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void InitTutorial(void);
void ShutdownTutorialChallenges(void);
void LoadTutorialAssets(void);
void UnloadTutorialAssets(void);
void StartTutorialChallenge(void);
void UpdateTutorial(void);
void TutorialEvent(int a, int b, int c);
int DrawTutorial(void);
void DrawTutorial3D(void);
int HandleTutorialKey(int unused, int key);
f32 GetTutorialTime(void);
int GetTutorialTaskState(void);
int IsTutorialDone(void);
void UpdateTutorialCamera(void);
int IsTutorialTaskActive(void);
int TutorialAllowsStunts(void);
int TutorialAllowsPause(void);
s32 GetTutorialLevel(void);
int CountMandatoryChallenges(void);
void CompleteAllTutorials(void);
int FindTutorialEvent(int n);
int CountTutorialEvents(void);
void RunTutorialEvent(int n);
int HandleTutorialMenuChoice(int key);
int CountEventChallenges(int event);
}

#endif
