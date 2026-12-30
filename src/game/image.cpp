// Image helpers: null-safe wrappers around the gx image module.
// Get, release, picture count, size, bounds test, draw and cropped draw.
#include <string.h>
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/gart.h"
#include "game/image.h"
#include "game/round.h"


u8 gImageNameWarned;

// The art set called name (gArtGet), or 0 for a name longer than 15 characters, which is reported only the first time.
gArtSet* gxGetImage(const char* name) {
    if (strlen(name) > 15) {
        if (!gImageNameWarned) {
            DebugPrint("image: gxGetImage(\"%s\"): Name is too long. Won't report again.", name);
        }
        gImageNameWarned = 1;
        return 0;
    }
    return gArtGet(name);
}

// Drops one reference to a non-null image and frees the art set on its last release.
void ReleaseImage(gArtSet* img) {
    if (img) {
        gArtForget(img);
    }
}

// Returns the art set's picture count, or 1 for a null image.
int GetImagePictureCount(gArtSet* img) {
    if (img) {
        return CountArtSetPictures(img);
    }
    return 1;
}

// The width is 1 for a null image, 0 for a missing first picture,
// or the rounded width of picture zero.
int GetImageWidth(gArtSet* img) {
    if (img) {
        f32 f = GetPictureWidth(img, 0);
        return Round(f);
    }
    return 1;
}

// The height is 1 for a null image, 0 for a missing first picture,
// or the rounded height of picture zero.
int GetImageHeight(gArtSet* img) {
    if (img) {
        f32 f = GetArtHeight(img, 0);
        return Round(f);
    }
    return 1;
}

// Returns false for a null image. Otherwise checks 0 <= x < width and 0 <= y < height.
int IsPixelInBounds(gArtSet* img, int x, int y, int) {
    if (img) {
        return x >= 0 && y >= 0 && x < GetImageWidth(img) && y < GetImageHeight(img);
    }
    return 0;
}

// Draws the requested frame at its own size if the image and frame exist.
void DrawImageFrame(gArtSet* img, int frame, f32 x, f32 y, f32 z) {
    if (img) {
        DrawArtPictureAtPosition(img, frame, x, y, z);
    }
}

// Draws an existing image frame at the supplied position and size with color -1.
void DrawImageWithParams(gArtSet* img, int frame, f32 x, f32 y, f32 z, f32 width, f32 height) {
    if (img) {
        DrawArtPictureRect(img, x, y, z, width, height, frame, -1);
    }
}

// Slider and SimpleSlider draw a cropped picture at Z zero if the image and frame exist.
void DrawCroppedImage(gArtSet* img, int frame, f32 x, f32 y, f32 unusedZ,
                 f32 width, f32 height, f32 left, f32 top, f32 right, f32 bottom) {
    if (img) {
        DrawCroppedPicture(img, frame, x, y, width, height,
                     left, top, right, bottom, -1);
    }
}
