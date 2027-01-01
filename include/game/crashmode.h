#ifndef GAME_CRASHMODE_H
#define GAME_CRASHMODE_H
// Crash recovery (crashmode.cpp; its top says what happens from a wreck to the respawn).
#include "game/common.h"

// phystask.cpp InitializeRacePhysics: makes the race's CrashMode.
void InitializeCrashMode(void);
// The crash gauge, while the view's crash slot is active (racerslot.cpp): BetaCar::DrawHud, RacingOverlay::Draw.
int DrawBoostGauge(int view);
// cardmg.cpp CrashCar, at each wreck.
void InitCrashState(int car);
// gameloop.cpp DrawRaceFrame, each race frame (replays draw their own, without it).
void DrawWhiteout(void);

#endif
