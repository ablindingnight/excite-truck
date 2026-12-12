// Road opacity map (0x802C2074-0x802C2298): the "roadopac.tex" texture (falling back to "df_rdopc.tex")
// and, when an editable copy exists, writing grey values into it at world positions (mapped to texels around
// the centre) and saving it as "roadopac.tga". Names are guesses apart from the strings.
// Talks to: texture, drtex, simpletga, res.
#include "game/common.h"
#include "game/simpletga.h"
#include "game/res.h"
#include "game/texture.h"
#include "game/moduletag.h"
#include "game/mathutil.h"

extern "C" {
void SetTexturePixelI4(void* tex, int x, int y, u32 color);
}



s32 gRoadOpacityTexture;
SimpleTGA* gRoadOpacityImage;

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
        SimpleTGA* im = gRoadOpacityImage;
        int row = im->height - 1 - pz;
        im->pixels[px + row * im->width] = c;
        SetTexturePixelI4(GetGxTexture(gRoadOpacityTexture), px, pz, c);
    }
}

}  // extern "C"
