#ifndef GAME_BIRDS_H
#define GAME_BIRDS_H
// Bird flocks (birds.cpp): its functions, as it defines them.
#include "game/common.h"

extern "C" {
void LoadBirdFlocks(void);
void FreeFlocks(void);
void InitBirdFlocks(void);
void UpdateFlocks(void);
void DrawBirds(void);
}

#endif
