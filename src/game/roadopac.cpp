// Road opacity map (0x802C2074-0x802C2298): the "roadopac.tex" texture (falling back to "df_rdopc.tex")
// and, when an editable copy exists, writing grey values into it at world positions (mapped to texels around
// the centre) and saving it as "roadopac.tga". Names are guesses apart from the strings.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/mathutil.h"

extern "C" {
int ResourceExists(const char* name);         // resource exists
s32 LoadTextureByName(const char* name, int a);  // texture handle
void gxForgetTexture(s32 tex);
void* GetGxTexture(s32 handle);
void SetTexturePixelI4(void* tex, int x, int y, u32 color);
}

// An editable 32-bit image.
struct OpacImage {
    s32 w;      // offset 0x0
    s32 h;      // offset 0x4
    u32* data;  // offset 0x8
};

extern "C" {
void FreeSimpleTGA(OpacImage* img);
void save_simple_tga(const char* name, OpacImage* img);
}

static inline void Plot(OpacImage* im, int x, int y, u32 c) { im->data[x + (im->h - 1 - y) * im->w] = c; }

s32 gRoadOpacityTexture;
OpacImage* gRoadOpacityImage;

extern "C" {

s32 LoadTextureIfExists(const char* name) {
    int ok = name && ResourceExists(name);
    if (ok) {
        return LoadTextureByName(name, 0);
    }
    return -2;
}

void ForgetRoadOpacityTexture(s32* tex) {
    if (*tex != -2) {
        gxForgetTexture(*tex);
        *tex = -2;
    }
}

s16 WorldToRoadOpacityPixel(int x) { return (x << 8) / 1024 + 0x80; }

void LoadRoadOpacityTexture(void) {
    gRoadOpacityTexture = LoadTextureIfExists("roadopac.tex");
    if (gRoadOpacityTexture == -2) {
        gRoadOpacityTexture = LoadTextureIfExists("df_rdopc.tex");
    }
}

void FreeRoadOpacity(void) {
    ForgetRoadOpacityTexture(&gRoadOpacityTexture);
    if (gRoadOpacityImage) {
        FreeSimpleTGA(gRoadOpacityImage);
        gRoadOpacityImage = 0;
    }
}

s32 GetRoadOpacityTexture(void) { return gRoadOpacityTexture; }

void SaveRoadOpacityTga(void) {
    if (gRoadOpacityImage) {
        save_simple_tga("roadopac.tga", gRoadOpacityImage);
    }
}

void SetRoadOpacityPixel(int x, int z, u32 v) {
    if (gRoadOpacityImage) {
        u32 c = ARGB(v, v, v, v);
        s16 px = WorldToRoadOpacityPixel(x);
        s16 pz = WorldToRoadOpacityPixel(z);
        OpacImage* im = gRoadOpacityImage;
        int row = im->h - 1 - pz;
        im->data[px + row * im->w] = c;
        SetTexturePixelI4(GetGxTexture(gRoadOpacityTexture), px, pz, c);
    }
}

}  // extern "C"
