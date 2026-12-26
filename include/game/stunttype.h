#ifndef GAME_STUNTTYPE_H
#define GAME_STUNTTYPE_H

// Tracker::Type(): indexes gStuntNames, gStuntLabels, gSuperStuntLabels and gStuntFinalStatsLabels. Names follow
// gStuntLabels (kStuntCarWreck's key in gStuntNames reuses "car_hit_car").
enum StuntType {
    kStuntAir = 0,
    kStuntLandingBoost = 1,
    kStuntOffroad = 2,
    kStuntDrift = 3,
    kStuntTreeRun = 4,
    kStuntTurboTreeRun = 5,
    kStuntHighSpeed = 6,
    kStunt360 = 7,
    kStuntRoll = 8,
    kStuntCarThrow = 9,
    kStuntJumpCombo = 10,
    kStuntCarHitCar = 11,
    kStuntCarWreck = 12,
    kStuntCrash = 13,
    kStuntRing = 14,
    kStuntCount = 15
};

#endif
