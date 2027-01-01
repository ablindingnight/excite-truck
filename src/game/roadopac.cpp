// Supplies the map that controls how much of the road shows over the ground.
// During terrain setup the game looks for roadopac.tex. If that name is missing, the game tries
// df_rdopc.tex instead. If a name exists but its texture cannot be loaded, the texture loader tries
// badtex.tex. Road strips use the opacity map alongside the road texture. Terrain cleanup releases the map.
// Unused: the terrain editor would paint the map and try to save a copy as roadopac.tga.
// The game never opens that editor or creates the editable image.
// Talks to: groundvis, texture, xlobj, gndtex, tedash, drtex, simpletga.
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

// Looks for a texture by name and asks to load it if present.
s32 LoadTextureIfExists(const char* name) { return LoadOptionalTexture(name); }

// Releases the texture if present and marks it missing.
void ForgetRoadOpacityTexture(s32* tex) { ForgetOptionalTexture(tex); }

// Unused: would divide a horizontal world coordinate by four, round toward zero and add 128 pixels.
s16 WorldToRoadOpacityPixel(int x) { return (x << 8) / 1024 + 0x80; }

// Tries the default map when the named road map is absent.
void LoadRoadOpacityTexture(void) {
    gRoadOpacityTexture = LoadTextureIfExists("roadopac.tex");
    if (gRoadOpacityTexture == -2) {
        gRoadOpacityTexture = LoadTextureIfExists("df_rdopc.tex");
    }
}

// Releases the road map.
// Unused: cleanup would also free any editable copy.
void FreeRoadOpacity(void) {
    ForgetRoadOpacityTexture(&gRoadOpacityTexture);
    if (gRoadOpacityImage) {
        FreeSimpleTGA(gRoadOpacityImage);
        gRoadOpacityImage = 0;
    }
}

// Gives the road drawing pass its opacity map, used alongside the road texture on a separate layer.
// Unused: if both map names were absent, this would give back the number that marks a missing texture.
s32 GetRoadOpacityTexture(void) { return gRoadOpacityTexture; }

// Unused: would try to save the editable image as roadopac.tga. The game never creates that image.
void SaveRoadOpacityTga(void) {
    if (gRoadOpacityImage) {
        save_simple_tga("roadopac.tga", gRoadOpacityImage);
    }
}

// Unused: would paint the same grey level into the colour and opacity of one image pixel.
// Only a four-bit intensity texture would also change, taking the top four bits of that grey level.
// The image and texture would use the same column but count rows from opposite ends.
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
