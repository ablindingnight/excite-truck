#ifndef GAME_TRISTRIP_H
#define GAME_TRISTRIP_H
// tristrip.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
int BeginTriStrip(int);
int AddStripVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int strip);
void EndTriStrip(void);
int BeginPrecipStrip(int unused, const ValVec3* dir, f32 width, u8 alpha);
void AddTriStripQuad(f32 x, f32 y, f32 z);
void EndTriStripSprites(void);
int InitSkidSpline(int max, int subdiv, f32 scale);
void EndTriStripMode(void);
void AddSkidRibbonSegment(const ValVec3* p, const ValVec3* tan, const ValVec3* side, int draw, f32 alpha);
}

#endif
