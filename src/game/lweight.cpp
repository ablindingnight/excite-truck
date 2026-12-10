// Layer weights (0x802BB87C-0x802BC328): the six terrain material weight maps (matmap_b/g/r and
// matmap2_b/g/r), editor painting into them, and saving them back as two .tga images. Names are
// guesses apart from the file names and messages.
// Talks to: texture, drtex, simpletga, res; used by faninfo and the terrain editor.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/mathutil.h"
#include "game/strcat.h"
#include "game/strcopy.h"

extern "C" {
char* strchr(const char* s, int c);
void* memset(void* dst, int c, size_t n);
int SafeSprintf(char* buf, int size, const char* fmt, ...);  // snprintf
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
int ResourceExists(const char* name);       // resource exists
s32 LoadTextureByName(const char* name, int flags);
void gxForgetTexture(s32 handle);
void* GetGxTexture(s32 handle);
u32 ReadTexturePixel(void* tex, int x, int y);
void SetTexturePixelI4(void* tex, int x, int y, u32 color);
u8 IsMemAllowedWhenDisabled(void);
void MemAllowWhenDisabled(void);
void MemForbidWhenDisabled(void);
u8 HasSwlmap(void);
int GetWaterLayer(void);
}

struct WeightImage {
    int w;     // offset 0x0
    int h;     // offset 0x4
    u32* data; // offset 0x8
};

extern "C" {
WeightImage* CreateSimpleTGAImage(int w, int h);
void FreeSimpleTGA(WeightImage* img);
void save_simple_tga(const char* name, WeightImage* img);
}

u8 gLayerWeightsFixed;        // weights fixed (one layer everywhere)
s32 gLayerWeightTextureHandles[6];    // weight texture handles
void* gGroundWeightTextures[6];  // weight textures


extern "C" {

s32 LoadWeightTexture(const char* name) {
    int ok = 0;
    if (name && ResourceExists(name)) {
        ok = 1;
    }
    if (ok) {
        return LoadTextureByName(name, 0);
    }
    return -2;
}

void ReleaseTextureHandle(s32* handle) {
    if (*handle != -2) {
        gxForgetTexture(*handle);
        *handle = -2;
    }
}

short WorldToWeightPixelX(short x) { return (x + 512) / 2; }

short WorldZToWeightMapY(short z) { return 511 - (z + 512) / 2; }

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

void SaveWeightImage(const char* name, int base) {
    WeightImage* img = CreateSimpleTGAImage(512, 512);
    if (img) {
        for (int x = 0; x < 512; x++) {
            for (int z = 0; z < 512; z++) {
                u32 pixel = 0;
                for (int k = 0; k < 3; k++) {
                    if (gGroundWeightTextures[base + k]) {
                        pixel |= ((ReadTexturePixel(gGroundWeightTextures[base + k], x, z) >> 8) & 0xFF) << (k * 8);
                    }
                }
                int y = img->h - 1 - z;
                img->data[y * img->w + x] = pixel;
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
        gGroundWeightTextures[i] = (gLayerWeightTextureHandles[i] == -2) ? NULL : GetGxTexture(gLayerWeightTextureHandles[i]);
    }
    gLayerWeightsFixed = HasSwlmap();
}

void ReleaseLayerWeightTextures(void) {
    for (int i = 0; i < 6; i++) {
        ReleaseTextureHandle(&gLayerWeightTextureHandles[i]);
        gGroundWeightTextures[i] = NULL;
    }
}

int GetLayerWeight(short x, short z, int layer) {
    if (gLayerWeightsFixed) {
        return layer == 1 ? 0xFF : 0;
    }
    u8 w = 0;
    if (gGroundWeightTextures[layer]) {
        short px = WorldToWeightPixelX(x);
        short pz = WorldZToWeightMapY(z);
        int out = px < 0 || px >= 512 || pz < 0 || pz >= 512;
        if (!out) {
            w = (ReadTexturePixel(gGroundWeightTextures[layer], WorldToWeightPixelX(x), WorldZToWeightMapY(z)) >> 8) & 0xFF;
        } else {
            w = layer == 2 ? 0xFF : 0;
        }
    }
    return w;
}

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

void SaveMaterialMapTgas(void) {
    CheckWeightMapSums();
    u8 was = IsMemAllowedWhenDisabled();
    if (!was) {
        MemAllowWhenDisabled();
    }
    SaveWeightImage("matmap", 0);
    SaveWeightImage("matmap2", 3);
    if (!was) {
        MemForbidWhenDisabled();
    }
}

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

u8 RepeatHighNibble(u8 v) { return (v & 0xF0) | (v >> 4); }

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

/* Helper name unproven: the six layer weights at one grid point */
static inline void ReadLayers(u8* cur, short x, short z) {
    for (int i = 0; i < 6; i++) {
        cur[i] = GetLayerWeight(x, z, i);
    }
}

// Stripped helper (name unproven): retail pools 0.0f BEFORE 0.5f, while the ?: rounding below creates 0.5f first.
// A never-called static function is dropped by the compiler but keeps its constants in creation order (FACTS:
// constants/strings of linker-stripped functions; romfont, crashmode PumpWindow).
static f32 Clamp0(f32 f) { return (f < 0.0f) ? 0.0f : f; }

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
                    int r = (int)((f < 0.0f) ? f - 0.5f : 0.5f + f);
                    next[i] = r;
                }
                if (locked != -1) {
                    u8 old = next[locked];
                    next[locked] = keepVal;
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

s32 GetWeightTexture(int i) { return gLayerWeightTextureHandles[i]; }

}  // extern "C"
