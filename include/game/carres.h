#ifndef GAME_CARRES_H
#define GAME_CARRES_H

#include "game/carlayout.h"

extern "C" {
// Shared vehicle layouts are reference counted by carlayout.cpp.
CarLayout* GetCarLayout(const char* car);
void DecrementLayoutReference(CarLayout* layout);
}

#endif
