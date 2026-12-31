#ifndef GAME_BETARACE_H
#define GAME_BETARACE_H
// Stunt race (betarace.cpp): its functions, as it defines them.
#include "game/common.h"

// AwardBetaCar's kind (also passed on to the stunt meters' Award).
enum AwardKind {
    kAwardBoostAreaJump = 0,  // a long enough jump landed in a boost area; never sent (no boost areas, boostman.cpp)
    kAwardGoodLanding = 1,
    kAwardBadLanding = 2,
    kAwardStarSequence = 3,     // a "?" pickup was taken; the value carries its action sequence's handle
    kAwardCrashScore = 4,       // crash mode's score for the crash
    kAwardRings = 5,            // the number of rings the player went through
    kAwardJumpBoost = 6,        // turbo was tapped on a jump
    kAwardAirSpins = 7,         // a run of air spins ended; the value is the spins counted
    kAwardTerrainLaunch = 8,    // moving terrain kicked the car into the air
    kAwardAirSpinProgress = 9   // air spins counted so far, while the run goes on
};

void AwardBetaCar(int id, int kind, f32 v);  // kind: an AwardKind
s32 GetBetaMeterTotal(int id);
void AddBetaRacePuddle(const ValVec3* pos, f32 radius);
void DrawBetaPopupStub(int, int, int);
f32 CalculateTimeLimit(int event, int difficulty);

#endif
