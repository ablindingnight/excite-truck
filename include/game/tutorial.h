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


#ifdef __cplusplus
extern "C" {
#endif
int CountMandatoryChallenges(void);
int CountTutorialEvents(void);
int DrawTutorial(void);
s32 GetTutorialLevel(void);
void CompleteAllTutorials(void);
void DrawTutorial3D(void);
int GetTutorialTaskState(void);
f32 GetTutorialTime(void);
int HandleTutorialKey(int unused, int key);
int HandleTutorialMenuChoice(int key);
void InitTutorial(void);
void LoadTutorialAssets(void);
void RunTutorialEvent(int n);
void ShutdownTutorialChallenges(void);
void StartTutorialChallenge(void);
int TutorialAllowsPause(void);
int TutorialAllowsStunts(void);
void UnloadTutorialAssets(void);
void UpdateTutorial(void);
void UpdateTutorialCamera(void);
#ifdef __cplusplus
}
#endif

#endif
