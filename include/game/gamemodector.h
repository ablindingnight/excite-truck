#ifndef GAME_GAMEMODECTOR_H
#define GAME_GAMEMODECTOR_H
// GameMode's constructor body, for the units that make a game mode (amaster, betarace, crushmaster, ringchal,
// zone). modeinl.cpp defines the out-of-line copy itself and does not include this.
#include "game/gamemode.h"

// Constructs the mode base without loading the arena or resetting race state.
inline GameMode::GameMode(void) {}

#endif
