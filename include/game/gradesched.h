#ifndef GAME_GRADESCHED_H
#define GAME_GRADESCHED_H
// gradesched.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void LoadGradeSchedule(void);
int GetGradeScoreThreshold(int grade);
int FindGradeForScore(int score);
int GetPassingGrade(void);
int GetCurrentGradeThreshold(void);
int GetNeededGrade(void);
void EndGradeSchedule(void);
}

#endif
