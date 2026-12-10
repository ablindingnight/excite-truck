#ifndef GAME_EVEMODE_H
#define GAME_EVEMODE_H

// The game mode whose event list ("eves") is loaded: gEveMode / GetEveMode(), LoadModeEves(mode).
// kEveNone means no eves are loaded.
enum EveMode {
    kEveArcade = 0x12F,
    kEveCareer = 0x130,
    kEveMulti = 0x131,
    kEveDemo = 0x132,
    kEveChallenge = 0x133,
    kEveNone = 0x134
};

#endif
