#ifndef GAME_SWLMAP_H
#define GAME_SWLMAP_H
// The ground and scenery share one overhead picture of the track.
#include "game/common.h"

void LoadSwlMapTexture(void);
void RenderSwlMap(void);
void FreeSwlMap(void);
s32 GetSwlMapTexture(void);

#endif
