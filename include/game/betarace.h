#ifndef GAME_BETARACE_H
#define GAME_BETARACE_H
// Stunt race (betarace.cpp): its functions, as it defines them.
#include "game/common.h"

extern "C" {
void AwardBetaCar(int id, int kind, f32 v);
s32 GetBetaMeterTotal(int id);
void AddBetaRacePuddle(const ValVec3* pos, f32 radius);
void DrawBetaPopupStub(int, int, int);
f32 CalculateTimeLimit(int event, int difficulty);
}

#endif
