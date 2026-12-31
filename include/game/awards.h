#ifndef GAME_AWARDS_H
#define GAME_AWARDS_H
// awards.cpp's functions that other files call, as it defines them. Callers: phystask, gameloop, deity, betarace,
// crushmaster, ringchal, zone, stunts, overlay, replay, amaster.
#include "game/common.h"
#include "game/stattype.h"

void InitAwards(void);
void ResetAwardsForRace(void);
void DisableAwardsForCar(int car);
void EnableAwardsForCar(int car);
void DisableHumanAwards(void);
void PauseAwardsIfEnabled(void);
void ResumeAwards(void);
void SubmitAwards(void);
void ShutdownAwards(void);
void RecordFinishPlace(int car, long place);
void PushRaceScoreAndGrade(int car, long score, long grade);
void AddAwardIntStat(StatType type, int car, long v);
void RecordAwardStat(StatType type, int car, f32 v);
void RecordAwardRaceTime(int car, int valid, f32 t);
void AwardsCarCollision(int, int, int);
void DrawAwardPopup(int car);
void StartAwardRecordAnimation(void);
void DrawAwards(void);
int IsAwardRecordAnimationDone(void);
void ClearAwardDisplay(void);
int HasEarnedGrade(void);

#endif
