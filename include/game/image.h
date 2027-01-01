#ifndef GAME_IMAGE_H
#define GAME_IMAGE_H
// Menu picture sets. When there is no set, the game draws nothing and has nothing to release (image.cpp).
struct gArtSet;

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

#endif
