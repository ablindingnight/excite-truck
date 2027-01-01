#ifndef GAME_GENDRAWLIST_H
#define GAME_GENDRAWLIST_H
// The game builds the start/finish line on the ground from a list of textured triangles.
#include "game/common.h"

class GenericDrawList;

GenericDrawList* CreateGenericDrawList(s32 max);
void DeleteGenericDrawList(GenericDrawList* list);
void AddTriangleStrip(GenericDrawList* list, f32 x, f32 y, f32 z, u32 color, f32 u, f32 v, int strip);
void DrawGenericDrawList(GenericDrawList* list);

#endif
