#ifndef GAME_GAMEMODECTOR_H
#define GAME_GAMEMODECTOR_H
// GameMode's constructor body. Where a unit includes it matters: before use to inline it (amaster,
// crushmaster, zone, betarace), at the end to call the out-of-line copy (ringchal). modeinl.cpp defines the
// out-of-line copy itself.
#include "game/gamemode.h"

inline GameMode::GameMode(void) {}

#endif
