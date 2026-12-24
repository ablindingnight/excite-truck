#ifndef GAME_GENDRAWLIST_H
#define GAME_GENDRAWLIST_H
// Generic triangle-strip draw lists (gendrawlist.cpp): its functions, as it defines them.
#include "game/common.h"

class GenericDrawList;

extern "C" {
GenericDrawList* CreateGenericDrawList(s32 max);
void DeleteGenericDrawList(GenericDrawList* list);
void AddTriangleStrip(GenericDrawList* list, f32 x, f32 y, f32 z, u32 color, f32 u, f32 v, int strip);
void DrawGenericDrawList(GenericDrawList* list);
}

#endif
