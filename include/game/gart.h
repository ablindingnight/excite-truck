#ifndef GAME_GART_H
#define GAME_GART_H

// Opaque reference-counted 2D art set; also backs the null-safe image API. Not a font record.
// Built-in types only (some units define their own u32). The gArt API (gart.cpp), one declaration for every caller. The handle is a gArtSet* everywhere: units that kept it
// in an int/u32 field truncate it on a 64-bit PC (port hazard C2, 2026-11-16). Every function is null-safe on the set.
typedef struct gArtSet gArtSet;  // C includers need the typedef

extern "C" {
void gArtStartCheck(void);                            // begin a 2D art batch
void HandleArtCleanup(void);                            // end it
gArtSet* gArtGet(const char* name);                 // load (or share) a set by file name
void gArtForget(gArtSet* art_set);                        // release
void DrawArtPictureAtPosition(gArtSet* art_set, int idx, float x, float y,
                              float z);  // draw image idx at x, y, z (its own size)
void DrawArtPictureRect(gArtSet* art_set, float x, float y, float z, float w, float h, int idx,
                        int color);  // draw scaled, tinted
void DrawCroppedPicture(gArtSet* art_set, int idx, float x, float y, float w, float h, float left, float top,
                        float right, float bottom, int color);  // draw a sub-rectangle (u/v bounds)
void DrawRotatedPicture(gArtSet* art_set, int idx, unsigned long color, float x, float y, float z, float w, float h,
                        float angle);  // rotated
void DrawGArtPictureAt(gArtSet* art_set, int idx, float x, float y, float z, float w, float h, int color);
float GetPictureWidth(gArtSet* art_set, int idx);                  // image width
float GetArtHeight(gArtSet* art_set, int idx);                  // image height
int CountArtSetPictures(gArtSet* art_set);                         // image count
}

#endif
