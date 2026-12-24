#ifndef GAME_TRACKMAP_H
#define GAME_TRACKMAP_H
// trackmap.cpp's functions that other files use, as it defines them.
#include "game/common.h"

class TrackMap;
struct gArtSet;

extern "C" {
TrackMap* CreateTrackMap(int player);
void FreeTrackMap(TrackMap* map);
void OnTrackMapFrame(void);
void DrawTrackMap(TrackMap* map, f32 x, f32 y, f32 w, f32 h);
int AddTrackMapIcon(const V2* pos, gArtSet* art, int part);
void ResetTrackMapMarker(int index);
}

#endif
