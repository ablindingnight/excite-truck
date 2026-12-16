#ifndef GAME_IMAGE_H
#define GAME_IMAGE_H
// Null-safe image wrappers. Handles originate in gxGetImage and refer to gArtSet objects.
struct gArtSet;
extern "C" {
gArtSet* gxGetImage(const char* name);
void ReleaseImage(gArtSet* image);
int GetImagePictureCount(gArtSet* image);
int GetImageWidth(gArtSet* image);
int GetImageHeight(gArtSet* image);
int IsPixelInBounds(gArtSet* image, int x, int y, int unused);
void DrawImageFrame(gArtSet* image, int frame, float x, float y, float z);
void DrawImageWithParams(gArtSet* image, int frame, float x, float y, float z, float width, float height);
void DrawCroppedImage(gArtSet* image, int frame, float x, float y, float unusedZ,
                 float width, float height, float left, float top, float right, float bottom);
}
#endif
