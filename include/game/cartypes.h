#ifndef GAME_CARTYPES_H
#define GAME_CARTYPES_H

// A letter identifies who drives each truck in race setup and in the truck's physics record at byte offset 0x1F0.
// The grid has player and computer trucks. Both count toward the map and results.
// Unused: a remote truck would count, a trailer would not, and an extra truck would count only under
// the unused one-truck setup.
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
