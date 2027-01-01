#ifndef GAME_TRISTRIP_H
#define GAME_TRISTRIP_H
// One shared batch. Use BeginTriStrip for vertices, BeginPrecipStrip for streaks or InitSkidSpline
// for tire marks. End the current batch before starting the next one.
#include "game/common.h"

int BeginTriStrip(int);
int AddStripVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int strip);
void EndTriStrip(void);
int BeginPrecipStrip(int unused, const ValVec3* dir, f32 width, u8 alpha);
void AddTriStripQuad(f32 x, f32 y, f32 z);
void EndTriStripSprites(void);
int InitSkidSpline(int max, int subdiv, f32 scale);
void EndTriStripMode(void);
void AddSkidRibbonSegment(const ValVec3* p, const ValVec3* tan, const ValVec3* side, int draw, f32 alpha);

#endif
