#ifndef GAME_WORLDSTATE_H
#define GAME_WORLDSTATE_H
// The world that is drawn: the newest state packet of the physics (world.cpp).
#include "game/statepacket.h"

extern "C" StatePacket* GetWorld(void);
#endif
