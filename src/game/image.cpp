// Image helpers (0x802C5130-0x802C5390): null-safe wrappers around the gx image module.
// Names are guesses.
// Get, release, picture count, size, bounds test, draw and cropped draw.
// Called from: window, widgets, uiapi, uistyle, keyboard, mcstatus, popwarn, unlkmenu.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/gart.h"
#include "game/image.h"

extern "C" {

size_t strlen(const char* s);
void DebugPrint(const char* fmt, ...);  // debug print
void DrawArtPictureRect(gArtSet* img, f32 x, f32 y, f32 z, f32 width, f32 height, int frame, int color);
void DrawCroppedPicture(gArtSet* img, int frame, f32 x, f32 y, f32 width, f32 height,
                 f32 left, f32 top, f32 right, f32 bottom, int color);

}  // extern "C"

u8 gImageNameWarned;

extern "C" {

void* gxGetImage(const char* name) {
    if (strlen(name) > 15) {
        if (!gImageNameWarned) {
            DebugPrint("image: gxGetImage(\"%s\"): Name is too long. Won't report again.", name);
        }
        gImageNameWarned = 1;
        return 0;
    }
    return gArtGet(name);
}

void ReleaseImage(void* img) {
    if (img) {
        gArtForget(static_cast<gArtSet*>(img));
    }
}

int GetImagePictureCount(void* img) {
    if (img) {
        return CountArtSetPictures(static_cast<gArtSet*>(img));
    }
    return 1;
}

int GetImageWidth(void* img) {
    if (img) {
        f32 f = GetPictureWidth(static_cast<gArtSet*>(img), 0);
        return f < 0.0f ? f - 0.5f : 0.5f + f;
    }
    return 1;
}

int GetImageHeight(void* img) {
    if (img) {
        f32 f = GetArtHeight(static_cast<gArtSet*>(img), 0);
        return f < 0.0f ? f - 0.5f : 0.5f + f;
    }
    return 1;
}

int IsPixelInBounds(void* img, int x, int y, int) {
    int r;
    if (img) {
        r = 0;
        if (x >= 0 && y >= 0 && x < GetImageWidth(img) && y < GetImageHeight(img)) {
            r = 1;
        }
    } else {
        r = 0;
    }
    return r;
}

void DrawImageFrame(void* img, int frame, f32 x, f32 y, f32 z) {
    if (img) {
        DrawArtPictureAtPosition(static_cast<gArtSet*>(img), frame, x, y, z);
    }
}

void DrawImageWithParams(void* img, int frame, f32 x, f32 y, f32 z, f32 width, f32 height) {
    if (img) {
        DrawArtPictureRect(static_cast<gArtSet*>(img), x, y, z, width, height, frame, -1);
    }
}

void DrawCroppedImage(void* img, int frame, f32 x, f32 y, f32 unusedZ,
                 f32 width, f32 height, f32 left, f32 top, f32 right, f32 bottom) {
    if (img) {
        DrawCroppedPicture(static_cast<gArtSet*>(img), frame, x, y, width, height,
                     left, top, right, bottom, -1);
    }
}

}  // extern "C"
