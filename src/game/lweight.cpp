// Six maps tell the ground renderer how much of each material to draw in Excite Race, Challenge,
// Versus, Tutorial and replays. The water check can read the same maps under a truck.
// Track load needs both sets of three textures (matmap and matmap2, blue then green then red).
// GetLayerWeight samples a 512 by 512 grid. Two ground cells share a pixel along each axis,
// and increasing Z goes up the image. With a loaded map, a pixel off the edge favors layer 2.
// Unused: swlmap.tex would force reads to layer 1. US tracks lack it. The mode 21 editor brush
// and export to two TGA images are also unused.
// Talks to: InitGroundVis and ShutdownGroundVis load and release the maps through texture.
// gmat takes the handles for drawing. IsOverWater reads a weight through drtex.
#include "game/faninfo.h"
#include "game/drtex.h"
#include "game/gxtex.h"
#include "game/texture.h"
#include "game/res.h"
#include <string.h>
#include "game/common.h"
#include "game/lweight.h"
#include "game/simpletga.h"
#include "game/mem.h"

#include "game/groundvis.h"

#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/mathutil.h"
#include "game/strcat.h"
#include "game/strcopy.h"
#include "game/round.h"

u8 gLayerWeightsFixed;        // weights fixed (one layer everywhere)
s32 gLayerWeightTextureHandles[6];    // weight texture handles
GXTex* gGroundWeightTextures[6];  // weight textures

// Returns -2 for a missing layer map. The six-map loader treats that result as fatal.
s32 LoadWeightTexture(const char* name) { return LoadOptionalTexture(name); }

// Passes any handle other than -2 to gxForgetTexture and replaces it with -2.
void ReleaseTextureHandle(s32* handle) {
    if (*handle != -2) {
        gxForgetTexture(*handle);
        *handle = -2;
    }
}

// World x and z (-512 to 511) map to weight map pixels 0 to 511, two world units to a pixel; z is flipped.
short WorldToWeightPixelX(short x) { return (x + 512) / 2; }

// Maps world Z to a flipped weight texture row by halving Z plus 512 before subtracting from 511. No clamp.
short WorldZToWeightMapY(short z) { return 511 - (z + 512) / 2; }

// Writes the new weight of each layer that changed at this position into its texture.
void WriteLayerWeightPixels(short x, short z, const u8* weights, const u8* old) {
    int px = WorldToWeightPixelX(x);
    int pz = WorldZToWeightMapY(z);
    for (int i = 0; i < 6; i++) {
        if (gGroundWeightTextures[i] && weights[i] != old[i]) {
            u32 v = weights[i];
            SetTexturePixelI4(gGroundWeightTextures[i], px, pz, (v << 24) | (v << 16) | (v << 8) | v);
        }
    }
}

// Packs three layers into the low, next and third bytes of each pixel of a 512 by 512 .tga named after name.
void SaveWeightImage(const char* name, int base) {
    SimpleTGA* img = CreateSimpleTGAImage(512, 512);
    if (img) {
        for (int x = 0; x < 512; x++) {
            for (int z = 0; z < 512; z++) {
                u32 pixel = 0;
                for (int k = 0; k < 3; k++) {
                    if (gGroundWeightTextures[base + k]) {
                        pixel |= ((ReadTexturePixel(gGroundWeightTextures[base + k], x, z) >> 8) & 0xFF) << (k * 8);
                    }
                }
                int y = img->height - 1 - z;
                img->pixels[y * img->width + x] = pixel;
            }
        }
        char path[0x80];
        SafeStrCopy(path, name, sizeof(path));
        if (strchr(path, '.')) {
            char* dot = strchr(path, '.');
            *dot = '\0';
        }
        StrNCat(path, ".tga", sizeof(path));
        save_simple_tga(path, img);
        FreeSimpleTGA(img);
    }
}

// Loads matmap_b/g/r.tex for layers 0 to 2 and matmap2_b/g/r.tex for layers 3 to 5; a missing one is a fatal error.
void LoadLayerWeightMaps(void) {
    int i;
    const char* chans;
    const char* names[2] = {"matmap", "matmap2"};
    i = 0;
    chans = "bgr";
    for (; i < 6; i++) {
        char buf[0x20];
        SafeSprintf(buf, sizeof(buf), "%s_%c.tex", names[i / 3], chans[i % 3]);
        gLayerWeightTextureHandles[i] = LoadWeightTexture(buf);
        if (gLayerWeightTextureHandles[i] == -2) {
            GamePanic("lweight: no matmap texture for layer %d?", i);
        }
        gGroundWeightTextures[i] =
            (gLayerWeightTextureHandles[i] == -2) ? NULL : GetGxTexture(gLayerWeightTextureHandles[i]);
    }
    gLayerWeightsFixed = HasSwlmap();
}

// Runs ReleaseTextureHandle for all six layers and clears each corresponding ground weight texture pointer.
void ReleaseLayerWeightTextures(void) {
    for (int i = 0; i < 6; i++) {
        ReleaseTextureHandle(&gLayerWeightTextureHandles[i]);
        gGroundWeightTextures[i] = NULL;
    }
}

// Fixed reads give layer 1 full weight. Otherwise a missing texture gives zero, and a pixel outside
// a loaded map gives layer 2 full weight. The bounds check comes after integer division.
u32 GetLayerWeight(short x, short z, int layer) {
    if (gLayerWeightsFixed) {
        return layer == 1 ? 0xFF : 0;
    }
    u8 w = 0;
    if (gGroundWeightTextures[layer]) {
        short px = WorldToWeightPixelX(x);
        short pz = WorldZToWeightMapY(z);
        int out = px < 0 || px >= 512 || pz < 0 || pz >= 512;
        if (!out) {
            w = (ReadTexturePixel(gGroundWeightTextures[layer], WorldToWeightPixelX(x), WorldZToWeightMapY(z)) >> 8) &
                0xFF;
        } else {
            w = layer == 2 ? 0xFF : 0;
        }
    }
    return w;
}

// Unused: sends pixel sums other than 255 to the silent DebugPrint.
void CheckWeightMapSums(void) {
    for (int x = 0; x < 512; x++) {
        for (int z = 0; z < 512; z++) {
            u32 sum = 0;
            for (int i = 0; i < 6; i++) {
                if (gGroundWeightTextures[i]) {
                    sum += (ReadTexturePixel(gGroundWeightTextures[i], x, z) >> 8) & 0xFF;
                }
            }
            if (sum != 0xFF) {
                DebugPrint("at %d,%d: %d", x, z, sum);
            }
        }
    }
}

// Unused: checks the sums, then tries to save layers 0 to 2 as matmap.tga and 3 to 5 as matmap2.tga.
void SaveMaterialMapTgas(void) {
    CheckWeightMapSums();
    HeapGuard guard;
    SaveWeightImage("matmap", 0);
    SaveWeightImage("matmap2", 3);
}

// Unused mode 21 paint check. A sum other than 255 would send six weights and the layer to silent DebugPrint.
void CheckWeightSum(const u8* w, int adj) {
    u32 sum = 0;
    for (int i = 0; i < 6; i++) {
        sum += w[i];
    }
    if (sum != 0xFF) {
        DebugPrint("I AM THE COOLEST EVAR! (%d %d %d %d %d %d) (adj %d)", w[0], w[1], w[2], w[3], w[4],
                    w[5], adj);
    }
}

// Unused terrain painting path. Copies the upper four bits into both nibbles before summing layer weights.
u8 RepeatHighNibble(u8 v) { return (v & 0xF0) | (v >> 4); }

// Unused: repeat each high nibble, then bring the sum to 255. Add a shortfall to the selected layer.
// Take an excess from that layer if possible, otherwise from layers 0 to 5 in order, skipping keep.
void NormalizeLayerWeights(u8* w, int layer, int keep) {
    for (int i = 0; i < 6; i++) {
        w[i] = RepeatHighNibble(w[i]);
    }
    int sum = 0;
    for (int i = 0; i < 6; i++) {
        sum += w[i];
    }
    if (sum == 0xFF) {
        return;
    }
    if (w[layer] >= sum - 0xFF) {
        w[layer] -= sum - 0xFF;
        return;
    }
    int d;
    for (int i = 0; sum != 0xFF && i < 6; i++) {
        if (i != keep) {
            d = w[i];
            if (sum - 0xFF < d) {
                d = sum - 0xFF;
            }
            sum -= d;
            w[i] -= d;
        }
    }
}

// Read all six layer weights at this grid position.
static inline void ReadLayers(u8* cur, short x, short z) {
    for (int i = 0; i < 6; i++) {
        cur[i] = GetLayerWeight(x, z, i);
    }
}

// Stripped helper: the game has 0.0f before 0.5f in this unit's constants, so a never-called
// function used them here.
static f32 Clamp0(f32 f) { return (f < 0.0f) ? 0.0f : f; }

// Unused: blends toward the brush value on one layer and zero on the others, then restores the
// water weight before normalization. Rejects the water layer, pixels outside the map and water
// weights of 128 or more. Returns 1 for an accepted sample even if no pixel changed.
int PaintLayerWeight(short x, short z, int layer, u8 value, f32 strength) {
    int done = 0;
    int locked = GetWaterLayer();
    if (layer != locked) {
        short px = WorldToWeightPixelX(x);
        short pz = WorldZToWeightMapY(z);
        int out = px < 0 || px >= 512 || pz < 0 || pz >= 512;
        if (!out) {
            u8 cur[6];
            ReadLayers(cur, x, z);
            if (locked == -1 || cur[locked] < 0x80) {
                u8 keepVal = (locked == -1) ? 0 : cur[locked];
                u8 next[6];
                memset(next, 0, sizeof(next));
                next[layer] = value;
                for (int i = 0; i < 6; i++) {
                    f32 f = Lerp(cur[i], next[i], strength);
                    next[i] = Round(f);
                }
                if (locked != -1) {
                    u8 old = next[locked];
                    next[locked] = keepVal;
                    // Not taken while strength is 0 to 1: the blend only lowers the water weight.
                    if (old > keepVal) {
                        next[layer] -= old - keepVal;
                    } else {
                        next[layer] -= keepVal - old;
                    }
                }
                NormalizeLayerWeights(next, layer, locked);
                CheckWeightSum(next, layer);
                WriteLayerWeightPixels(x, z, next, cur);
                done = 1;
            }
        }
    }
    return done;
}

// Returns the indexed layer's weight map handle. Ground drawing normally binds it to texture slot 3.
s32 GetWeightTexture(int i) { return gLayerWeightTextureHandles[i]; }
