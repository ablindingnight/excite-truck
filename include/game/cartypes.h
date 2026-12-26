#ifndef GAME_CARTYPES_H
#define GAME_CARTYPES_H

// A driver's character code in CarDef::type and CarBody::def.type (offset 0x1F0 in CarBody).
// CarTypeIsReal tests whether that entry counts as a racing car.
enum CarType {
    kCarPlayer = 'P',    // a human player
    kCarComputer = 'Q',  // a computer driver (raceload's default)
    kCarRemote = 'R', // a remote car (carinfo's IsRemote is its only use, and its other test is a stub)
    kCarExtra = 'S', // a trailing grid slot, not counted as racing; real only with RaceOpts flag 1
    kCarTrailer = 'T' // a trailer ("Trailer" driver)
};

struct RaceOpts;

void ResetTiresAndTweaks(void);
void CarTypeEnd(void);
int CarTypeIsReal(int type, const RaceOpts* opts);

#endif
