#ifndef GAME_GART_H
#define GAME_GART_H

// Reference-counted 2D art sets (gart.cpp; built-in types only; not a font record). Use gArtSet* handles
// throughout. Width, height and count return zero for a null set; pass a live set to draw or release.
typedef struct gArtSet gArtSet;  // C includers need the typedef

void gArtStartCheck(void);                            // panics if any art set is already open at UI startup
void HandleArtCleanup(void);                          // forgets every art set still open at UI shutdown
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

#endif
