#ifndef GAME_BETARACE_H
#define GAME_BETARACE_H
// Stunt race (betarace.cpp): its functions, as it defines them.
#include "game/common.h"

// AwardBetaCar's kind (also passed on to the stunt meters' Award). Kinds 3-9 stay numbers so far.
enum AwardKind {
    kAwardBoostAreaJump = 0,  // a long enough jump landed in a boost area
    kAwardGoodLanding = 1,
    kAwardBadLanding = 2
};

void AwardBetaCar(int id, int kind, f32 v);  // kind: an AwardKind
s32 GetBetaMeterTotal(int id);
void AddBetaRacePuddle(const ValVec3* pos, f32 radius);
void DrawBetaPopupStub(int, int, int);
f32 CalculateTimeLimit(int event, int difficulty);

#endif
