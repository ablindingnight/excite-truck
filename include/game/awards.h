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

#endif
