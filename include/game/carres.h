#ifndef GAME_CARRES_H
#define GAME_CARRES_H

#include "game/carlayout.h"

// Shared vehicle layouts are reference counted by carlayout.cpp.
extern "C" {
CarLayout* GetCarLayout(const char* name);
void DecrementLayoutReference(CarLayout* layout);
}

#endif
