#ifndef GAME_CARTYPES_H
#define GAME_CARTYPES_H

// A car's driver type, a character code: CarDef::type (raceload), CarBody's kind at 0x1F0 (car_type) and the
// race entry types. CarTypeIsReal (cartype.cpp) says which ones race.
enum CarType {
    kCarPlayer = 'P',    // a human player
    kCarComputer = 'Q',  // a computer driver (raceload's default)
    kCarRemote = 'R',    // a remote car (name unproven: carinfo's IsRemote is its only use, and its other test is a stub)
    kCarExtra = 'S',     // a trailing grid slot, not counted as racing; real only with RaceOpts flag 1
    kCarTrailer = 'T'    // a trailer ("Trailer" driver)
};

struct RaceOpts;
extern "C" int CarTypeIsReal(int type, const RaceOpts* opts);


#ifdef __cplusplus
extern "C" {
#endif
void CarTypeEnd(void);
void ResetTiresAndTweaks(void);
#ifdef __cplusplus
}
#endif

#endif
