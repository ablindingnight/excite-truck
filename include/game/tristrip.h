#ifndef GAME_TRISTRIP_H
#define GAME_TRISTRIP_H
// tristrip.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

int AddStripVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int strip);
int BeginTriStrip(int);
void EndTriStrip(void);

#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void AddTriStripQuad(f32 x, f32 y, f32 z);
int BeginPrecipStrip(int unused, const ValVec3* dir, f32 width, u8 alpha);
void EndTriStripMode(void);
void EndTriStripSprites(void);
int InitSkidSpline(int max, int subdiv, f32 scale);
#ifdef __cplusplus
}
#endif

#endif
