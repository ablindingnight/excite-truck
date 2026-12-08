#ifndef GAME_STATTYPE_H
#define GAME_STATTYPE_H

// The kinds of statistic (stats.cpp). Names unproven; most come from the text keys.
enum StatType {
    kStatNone = 0,
    kStatJump = 0x40901,
    kStatDrift = 0x40902,
    kStatAirSpin = 0x48203,
    kStatJumpCombo = 0x50204,
    kStatFinish = 0x22205,
    kStatCloseCall = 0x41206,
    kStatRaceTime = 0x20507,
};

#endif
