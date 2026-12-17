#ifndef GAME_IMAGE_H
#define GAME_IMAGE_H
// Null-safe image wrappers. Handles originate in gxGetImage and refer to gArtSet objects.
struct gArtSet;

extern "C" {
gArtSet* gxGetImage(const char* name);
void ReleaseImage(gArtSet* img);
int GetImagePictureCount(gArtSet* img);
int GetImageWidth(gArtSet* img);
int GetImageHeight(gArtSet* img);
int IsPixelInBounds(gArtSet* img, int x, int y, int );
void DrawImageFrame(gArtSet* img, int frame, float x, float y, float z);
void DrawImageWithParams(gArtSet* img, int frame, float x, float y, float z, float width, float height);
void DrawCroppedImage(gArtSet* img, int frame, float x, float y, float unusedZ, float width, float height, float left,
                      float top, float right, float bottom);
}

#endif
