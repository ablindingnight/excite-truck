#ifndef GAME_AWARDS_H
#define GAME_AWARDS_H
// awards.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void PushRaceScoreAndGrade(int car, long score, long grade);
void RecordAwardRaceTime(int car, int valid, f32 t);

void RecordFinishPlace(int car, long place);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void AwardsCarCollision(int, int, int);
void DisableHumanAwards(void);
int HasEarnedGrade(void);
void ClearAwardDisplay(void);
void DisableAwardsForCar(int car);
void DrawAwardPopup(int car);
void DrawAwards(void);
void EnableAwardsForCar(int car);
void InitAwards(void);
int IsAwardRecordAnimationDone(void);
void PauseAwardsIfEnabled(void);
void ResetAwardsForRace(void);
void ResumeAwards(void);
void ShutdownAwards(void);
void StartAwardRecordAnimation(void);
void SubmitAwards(void);
#ifdef __cplusplus
}
#endif

#endif
