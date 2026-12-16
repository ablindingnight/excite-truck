#ifndef GAME_GRADESCHED_H
#define GAME_GRADESCHED_H
// gradesched.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

int FindGradeForScore(int score);
int GetPassingGrade(void);
int GetGradeScoreThreshold(int grade);

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern "C" {
#endif

int GetCurrentGradeThreshold(void);
int GetNeededGrade(void);
void EndGradeSchedule(void);
void LoadGradeSchedule(void);
#ifdef __cplusplus
}
#endif

#endif
