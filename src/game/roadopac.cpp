// Road opacity map: the "roadopac.tex" texture (falling back to "df_rdopc.tex")
// and, when an editable copy exists, writing grey values into it at world positions (mapped to texels around
// the centre) and saving it as "roadopac.tga".
// Talks to: texture, drtex, simpletga, res.
#include "game/drtex.h"
#include "game/texture.h"
#include "game/res.h"
#include "game/common.h"
#include "game/roadopac.h"
#include "game/simpletga.h"


#include "game/moduletag.h"
#include "game/mathutil.h"



s32 gRoadOpacityTexture;
SimpleTGA* gRoadOpacityImage;

s32 LoadTextureIfExists(const char* name) { return LoadOptionalTexture(name); }

void ForgetRoadOpacityTexture(s32* tex) { ForgetOptionalTexture(tex); }

s16 WorldToRoadOpacityPixel(int x) { return (x << 8) / 1024 + 0x80; }

// Tries roadopac.tex and replaces the result with a df_rdopc.tex lookup only when the first result is -2.
void LoadRoadOpacityTexture(void) {
    gRoadOpacityTexture = LoadTextureIfExists("roadopac.tex");
    if (gRoadOpacityTexture == -2) {
        gRoadOpacityTexture = LoadTextureIfExists("df_rdopc.tex");
    }
}

// Forgets the road opacity texture and, if present, frees the image and clears its pointer.
void FreeRoadOpacity(void) {
    ForgetRoadOpacityTexture(&gRoadOpacityTexture);
    if (gRoadOpacityImage) {
        FreeSimpleTGA(gRoadOpacityImage);
        gRoadOpacityImage = 0;
    }
}

s32 GetRoadOpacityTexture(void) { return gRoadOpacityTexture; }

// The road opacity image stays null, so the call to save_simple_tga for roadopac.tga never runs.
void SaveRoadOpacityTga(void) {
    if (gRoadOpacityImage) {
        save_simple_tga("roadopac.tga", gRoadOpacityImage);
    }
}

// When gRoadOpacityImage exists, writes grey opacity (opacity in all four ARGB bytes) at the pixel for world x and z,
// both into the image (rows stored bottom row first) and into the road opacity texture.
void SetRoadOpacityPixel(int x, int z, u32 opacity) {
    if (gRoadOpacityImage) {
        u32 c = ARGB(opacity, opacity, opacity, opacity);
        s16 px = WorldToRoadOpacityPixel(x);
        s16 pz = WorldToRoadOpacityPixel(z);
        // The image is stored bottom row first.
        int i = gRoadOpacityImage->height - 1 - pz;
        i = px + i * gRoadOpacityImage->width;
        gRoadOpacityImage->pixels[i] = c;
        SetTexturePixelI4(GetGxTexture(gRoadOpacityTexture), px, pz, c);
    }
}
