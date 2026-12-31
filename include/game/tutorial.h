#ifndef GAME_TUTORIAL_H
#define GAME_TUTORIAL_H
// Declares tutorial challenge lifecycle, input, HUD/3D draw, event-progress queries, and tutorial menu hooks.
// Implemented by tutorial.cpp; used by 17 other race-mode, physics, overlay, and menu files.

struct EventInfo;
// Most of tutorial.cpp's functions that other files call; CreateChallengeSubTaskMgr is in gamemode.h and
// QueryTutorialTask in respawn.h.
#include "game/common.h"

void InitTutorial(void);
void ShutdownTutorialChallenges(void);
void LoadTutorialAssets(void);
void UnloadTutorialAssets(void);
void StartTutorialChallenge(void);
void UpdateTutorial(void);
void TutorialEvent(int event, int car, int value);
int DrawTutorial(void);
void DrawTutorial3D(void);
int HandleTutorialKey(int unused, int key);
f32 GetTutorialIntroTime(void);
int IsTutorialTaskLeaving(void);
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
int HandleTutorialMenuChoice(int choice);
int CountEventChallenges(int event);

#endif
